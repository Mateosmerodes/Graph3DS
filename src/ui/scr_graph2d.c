// Modo gráfica 2D: lista de funciones (inferior) y plano cartesiano (superior).
#include "ui/app.h"
#include "ui/theme.h"
#include "platform/gfx.h"
#include "core/format.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PLOT_Y 18
#define PLOT_H (SCR_H - PLOT_Y)
#define ROW_Y 24
#define ROW_H 26
#define TOOL_Y (ROW_Y + GRAPH_SLOTS * ROW_H + 2)

static PlotTrace traces[GRAPH_SLOTS];
static const char *const XVAR[] = {"x"};
static const char *const STYLE_NAMES[3] = {"fina", "gruesa", "puntos"};
// sombreado del área: valores de f y g por columna de la pantalla superior
static float shade_f[TOP_W + 1], shade_g[TOP_W + 1];
static float ix_y[AREA_MAX_X];

void g2_invalidate(App *a)
{
	a->g2.compiled = false;
	a->g2.dirty = true;
	a->g2.area_dirty = true;
}

// admite "y = expr" y "f(x) = ..." en el campo: se queda con la expresión
static const char *strip_lhs(const char *s)
{
	while (*s == ' ') s++;
	if ((s[0] == 'y' || s[0] == 'Y') && (s[1] == '=' || (s[1] == ' ' && strchr(s, '=') && strchr(s, '=') < s + 4)))
		return strchr(s, '=') + 1;
	return s;
}

static void compile_all(App *a)
{
	Graph2DState *g = &a->g2;
	for (int i = 0; i < GRAPH_SLOTS; i++) {
		const char *src = strip_lhs(a->cfg.slots[i].expr);
		g->msg[i][0] = 0;
		g->err[i] = E_OK;
		if (!*src) { g->prog[i].n = 0; continue; }
		g->err[i] = fx_compile(&g->prog[i], src, 1, XVAR, &a->cfg.s, &a->st, g->msg[i], sizeof g->msg[i]);
		if (g->err[i] && !g->msg[i][0]) g3_strlcpy(g->msg[i], g3_err_name(g->err[i]), sizeof g->msg[i]);
	}
	g->compiled = true;
	g->dirty = true;
}

static void resample(App *a)
{
	Graph2DState *g = &a->g2;
	if (!g->compiled) compile_all(a);
	u64 t0 = now_us();
	g->last_evals = 0;
	for (int i = 0; i < GRAPH_SLOTS; i++) {
		traces[i].n = 0;
		if (!a->cfg.slots[i].enabled || g->err[i] || g->prog[i].n == 0) continue;
		plot_sample(&g->prog[i], &a->cfg.view, TOP_W, PLOT_H, 60000, &traces[i]);
		g->last_evals += traces[i].evals;
	}
	g->last_us = now_us() - t0;
	g->dirty = false;
	g->vis_dirty = true;
}

// ---------------------------------------------------------------- área

static bool slot_ok(App *a, int i)
{
	return i >= 0 && i < GRAPH_SLOTS && a->cfg.slots[i].enabled && !a->g2.err[i] && a->g2.prog[i].n > 0;
}

// segunda función: -1 (eje x) o un índice válido distinto de f
static void area_fix_g(App *a)
{
	Graph2DState *g = &a->g2;
	if (g->area_g == g->sel || (g->area_g >= 0 && !slot_ok(a, g->area_g))) g->area_g = -1;
}

static void area_compute(App *a)
{
	Graph2DState *g = &a->g2;
	g->area_dirty = false;
	g->vis_dirty = true;
	area_fix_g(a);
	if (!slot_ok(a, g->sel)) { g->area_err = E_UNDEF; memset(&g->area, 0, sizeof g->area); g->area.why = "la funci\xC3\xB3n seleccionada no es v\xC3\xA1lida"; return; }
	FxProg *pg = g->area_g >= 0 ? &g->prog[g->area_g] : NULL;
	double tol = a->cfg.s.tol > 1e-13 ? a->cfg.s.tol : 1e-13;
	g->area_err = area_between(area_fx, &g->prog[g->sel], pg ? area_fx : NULL, pg, g->area_a, g->area_b, tol, &g->area);
}

// intersecciones visibles y sombreado (dependen de la vista)
static void area_visible(App *a)
{
	Graph2DState *g = &a->g2;
	View2D *v = &a->cfg.view;
	g->vis_dirty = false;
	g->nix = 0;
	if (!slot_ok(a, g->sel)) return;
	FxProg *pf = &g->prog[g->sel];
	FxProg *pg = g->area_g >= 0 ? &g->prog[g->area_g] : NULL;
	unsigned fl;
	G3Err e;
	g->nix = area_intersections(area_fx, pf, pg ? area_fx : NULL, pg, v->xmin, v->xmax, g->ix, AREA_MAX_X, &fl, &e);
	for (int i = 0; i < g->nix; i++) ix_y[i] = (float)fx_eval(pf, g->ix[i], 0);
	for (int c = 0; c <= TOP_W; c++) {
		double x = view_wx(v, c, TOP_W);
		shade_f[c] = (float)fx_eval(pf, x, 0);
		shade_g[c] = pg ? (float)fx_eval(pg, x, 0) : 0.0f;
	}
}

// límites por defecto: el tramo entre intersecciones que contiene el cursor
static void area_default_limits(App *a)
{
	Graph2DState *g = &a->g2;
	View2D *v = &a->cfg.view;
	area_visible(a);
	if (g->nix >= 2) {
		int k = 0;
		for (int i = 0; i + 1 < g->nix; i++) if (g->ix[i] <= g->cur_x) k = i;
		if (k + 1 >= g->nix) k = g->nix - 2;
		g->area_a = g->ix[k];
		g->area_b = g->ix[k + 1];
	} else {
		double w = v->xmax - v->xmin;
		g->area_a = v->xmin + 0.25 * w;
		g->area_b = v->xmax - 0.25 * w;
	}
	g->area_dirty = true;
}

// mueve [a,b] al tramo anterior (dir < 0) o siguiente entre intersecciones visibles
static void area_step(App *a, int dir)
{
	Graph2DState *g = &a->g2;
	if (g->vis_dirty) area_visible(a);
	if (g->nix < 2) { app_toast(a, "Hacen falta dos intersecciones en la vista"); return; }
	double eps = 1e-9 * fmax(1.0, fabs(g->area_a));
	int k = -1;
	if (dir > 0) {
		for (int i = 0; i + 1 < g->nix; i++) if (g->ix[i] > g->area_a + eps) { k = i; break; }
	} else {
		for (int i = g->nix - 2; i >= 0; i--) if (g->ix[i] < g->area_a - eps) { k = i; break; }
	}
	if (k < 0) { app_toast(a, dir > 0 ? "No hay m\xC3\xA1s tramos a la derecha" : "No hay m\xC3\xA1s tramos a la izquierda"); return; }
	g->area_a = g->ix[k];
	g->area_b = g->ix[k + 1];
	g->area_dirty = true;
}

static void on_edit_limit(App *a, const char *text, int tag)
{
	CalcResult r;
	calc_execute(text, &a->cfg.s, &a->st, app_scratch(), &r);
	if (r.err || r.v.kind != VAL_NUM || r.v.n.kind == NUM_COMPLEX) { app_toast(a, "L\xC3\xADmite no v\xC3\xA1lido: %s", r.err ? r.msg : "debe ser real"); return; }
	double x = num_to_double(&r.v.n);
	if (!isfinite(x) || fabs(x) > 1e12) { app_toast(a, "L\xC3\xADmite fuera de rango"); return; }
	if (tag == 0) a->g2.area_a = x; else a->g2.area_b = x;
	a->g2.area_dirty = true;
}

static void area_toggle(App *a)
{
	Graph2DState *g = &a->g2;
	if (g->area_on) { g->area_on = false; return; }
	if (!slot_ok(a, g->sel)) { app_toast(a, "Selecciona una funci\xC3\xB3n activa y v\xC3\xA1lida"); return; }
	g->area_on = true;
	g->area_pick = 0;
	area_fix_g(a);
	area_default_limits(a);
}

static void on_edit_slot(App *a, const char *text, int tag)
{
	g3_strlcpy(a->cfg.slots[tag].expr, text, sizeof a->cfg.slots[tag].expr);
	if (text[0]) a->cfg.slots[tag].enabled = true;
	g2_invalidate(a);
	compile_all(a);
	if (a->g2.err[tag]) app_toast(a, "Y%d: %s", tag + 1, a->g2.msg[tag]);
	app_mark_dirty(a);
}

static void on_edit_x(App *a, const char *text, int tag)
{
	char out[96];
	bool err;
	CalcResult r;
	calc_execute(text, &a->cfg.s, &a->st, app_scratch(), &r);
	(void)out; (void)err; (void)tag;
	if (r.err || r.v.kind != VAL_NUM || r.v.n.kind == NUM_COMPLEX) { app_toast(a, "x no v\xC3\xA1lido: %s", r.err ? r.msg : "debe ser real"); return; }
	double x = num_to_double(&r.v.n);
	View2D *v = &a->cfg.view;
	if (x < v->xmin || x > v->xmax) {
		double half = 0.5 * (v->xmax - v->xmin);
		View2D n = {x - half, x + half, v->ymin, v->ymax};
		if (view_valid(&n)) *v = n;
		a->g2.dirty = true;
	}
	a->g2.cur_x = x;
	a->g2.cursor_on = true;
}

static void edit_slot(App *a, int i)
{
	char t[32];
	snprintf(t, sizeof t, "Funci\xC3\xB3n Y%d(x) =", i + 1);
	edit_begin(a, t, a->cfg.slots[i].expr, on_edit_slot, i);
	g3_strlcpy(a->edit.help, "Variable: x. Ej.: sin(x), x^2-1, f(x)", sizeof a->edit.help);
	a->kb.page = 0;
}

static void fit_y(App *a)
{
	Graph2DState *g = &a->g2;
	int s = g->sel;
	if (g->err[s] || g->prog[s].n == 0) { app_toast(a, "Selecciona una funci\xC3\xB3n v\xC3\xA1lida"); return; }
	static float vals[401];
	int n = 0;
	View2D *v = &a->cfg.view;
	for (int i = 0; i <= 400; i++) {
		double y = fx_eval(&g->prog[s], v->xmin + (v->xmax - v->xmin) * i / 400.0, 0);
		if (isfinite(y)) vals[n++] = (float)y;
	}
	if (n < 2) { app_toast(a, "Y%d no est\xC3\xA1 definida en la vista", s + 1); return; }
	// percentiles 2-98 para ignorar asíntotas
	for (int i = 1; i < n; i++) {   // ordenación por inserción (n <= 401)
		float t = vals[i];
		int j = i - 1;
		while (j >= 0 && vals[j] > t) { vals[j + 1] = vals[j]; j--; }
		vals[j + 1] = t;
	}
	double lo = vals[(int)(0.02 * (n - 1))], hi = vals[(int)(0.98 * (n - 1))];
	if (hi - lo < 1e-9) { lo -= 1; hi += 1; }
	double m = 0.08 * (hi - lo);
	View2D nv = {v->xmin, v->xmax, lo - m, hi + m};
	if (view_valid(&nv)) { *v = nv; g->dirty = true; app_mark_dirty(a); }
}

static void zoom(App *a, double f)
{
	Graph2DState *g = &a->g2;
	View2D *v = &a->cfg.view;
	double cx = 0.5 * (v->xmin + v->xmax), cy = 0.5 * (v->ymin + v->ymax);
	if (g->cursor_on && g->cur_x >= v->xmin && g->cur_x <= v->xmax) cx = g->cur_x;
	view_zoom(v, f, cx, cy);
	g->dirty = true;
	app_mark_dirty(a);
}

static void next_enabled(App *a, int dir)
{
	for (int k = 1; k <= GRAPH_SLOTS; k++) {
		int i = (a->g2.sel + dir * k + GRAPH_SLOTS * 2) % GRAPH_SLOTS;
		if (a->cfg.slots[i].enabled && a->cfg.slots[i].expr[0]) { a->g2.sel = i; return; }
	}
}

// barra de herramientas (común a los dos paneles)
#define TOOLS_N 6
#define TOOL_W ((BOT_W - 2.0f * (TOOLS_N + 1)) / TOOLS_N)

static void toolbar_touch(App *a, const Input *in)
{
	Graph2DState *g = &a->g2;
	View2D *v = &a->cfg.view;
	if (in->ty < TOOL_Y || in->ty >= TOOL_Y + 34) return;
	int b = (int)((in->tx - 2) / (TOOL_W + 2));
	switch (b) {
	case 0: zoom(a, 0.5); break;
	case 1: zoom(a, 2.0); break;
	case 2: view_reset(v, TOP_W, PLOT_H); g->dirty = true; app_mark_dirty(a); break;
	case 3: fit_y(a); break;
	case 4: {
		char t[32];
		fmt_double(g->cur_x, 8, t, sizeof t);
		edit_begin(a, "Evaluar en x =", t, on_edit_x, 0);
		a->edit.scalar_hint = true;
		a->kb.page = 0;
		break;
	}
	case 5: area_toggle(a); break;
	}
}

// panel del área (sustituye a la lista de funciones)
#define AR1 24
#define AR2 54
#define AR3 84
#define AR_RES 116
#define AR_BW ((BOT_W - 10) / 4.0f)

static void area_touch(App *a, const Input *in)
{
	Graph2DState *g = &a->g2;
	char t[40];
	if (touch_in(in, 0, AR1, BOT_W / 2 - 2, 26)) {
		// f: siguiente función activa
		next_enabled(a, 1);
		area_fix_g(a);
		g->area_dirty = true;
	} else if (touch_in(in, BOT_W / 2 + 2, AR1, BOT_W / 2 - 2, 26)) {
		// g: eje x -> funciones activas distintas de f -> eje x
		int k = g->area_g;
		for (int s = 0; s <= GRAPH_SLOTS; s++) {
			k = k + 1 >= GRAPH_SLOTS ? -1 : k + 1;
			if (k == -1 || (k != g->sel && slot_ok(a, k))) break;
		}
		g->area_g = k;
		g->area_dirty = true;
	} else if (touch_in(in, 0, AR2, BOT_W / 2 - 2, 26)) {
		fmt_double(g->area_a, 10, t, sizeof t);
		edit_begin(a, "L\xC3\xADmite inferior a =", t, on_edit_limit, 0);
		a->edit.scalar_hint = true;
		a->kb.page = 0;
	} else if (touch_in(in, BOT_W / 2 + 2, AR2, BOT_W / 2 - 2, 26)) {
		fmt_double(g->area_b, 10, t, sizeof t);
		edit_begin(a, "L\xC3\xADmite superior b =", t, on_edit_limit, 1);
		a->edit.scalar_hint = true;
		a->kb.page = 0;
	} else if (in->ty >= AR3 && in->ty < AR3 + 28) {
		int b = (int)((in->tx - 2) / (AR_BW + 2));
		if (b == 0) { g->area_a = g->cur_x; g->area_dirty = true; g->cursor_on = true; }
		else if (b == 1) { g->area_b = g->cur_x; g->area_dirty = true; g->cursor_on = true; }
		else if (b == 2) area_step(a, -1);
		else if (b == 3) area_step(a, 1);
	} else toolbar_touch(a, in);
}

void g2_update(App *a, const Input *in)
{
	Graph2DState *g = &a->g2;
	View2D *v = &a->cfg.view;
	if (!g->compiled) compile_all(a);
	// Circle Pad: desplazar el plano
	if (in->cx || in->cy) {
		view_pan_px(v, in->cx * 0.045, in->cy * 0.045, TOP_W, PLOT_H);
		g->dirty = true;
		app_mark_dirty(a);
	}
	double px = (v->xmax - v->xmin) / TOP_W;
	if (in->rep & KEY_DLEFT) { g->cur_x -= 2 * px; g->cursor_on = true; }
	if (in->rep & KEY_DRIGHT) { g->cur_x += 2 * px; g->cursor_on = true; }
	if (g->cursor_on && (g->cur_x < v->xmin || g->cur_x > v->xmax)) {
		// el cursor arrastra la vista
		double d = g->cur_x < v->xmin ? g->cur_x - v->xmin : g->cur_x - v->xmax;
		View2D n = {v->xmin + d, v->xmax + d, v->ymin, v->ymax};
		if (view_valid(&n)) { *v = n; g->dirty = true; }
	}
	int prev_sel = g->sel;
	if (in->rep & KEY_DUP) next_enabled(a, -1);
	if (in->rep & KEY_DDOWN) next_enabled(a, 1);
	if (g->sel != prev_sel && g->area_on) { area_fix_g(a); g->area_dirty = true; }
	if (in->down & KEY_X) zoom(a, 0.5);
	if (in->down & KEY_Y) zoom(a, 2.0);
	if (g->area_on) {
		// A fija a y b alternativamente en el cursor; B sale del modo área
		if (in->down & KEY_A) {
			if (g->area_pick == 0) g->area_a = g->cur_x; else g->area_b = g->cur_x;
			app_toast(a, g->area_pick == 0 ? "a fijado en el cursor (A otra vez: b)" : "b fijado en el cursor");
			g->area_pick ^= 1;
			g->area_dirty = true;
			g->cursor_on = true;
		}
		if (in->down & KEY_B) g->area_on = false;
		if (in->t_down) area_touch(a, in);
		if (g->dirty) resample(a);
		if (g->area_on && g->area_dirty) area_compute(a);
		if (g->area_on && g->vis_dirty) area_visible(a);
		return;
	}
	if (in->down & KEY_A) edit_slot(a, g->sel);
	if (in->down & KEY_B) {
		GraphSlot *s = &a->cfg.slots[g->sel];
		s->enabled = !s->enabled;
		g->dirty = true;
		app_mark_dirty(a);
	}
	if (in->down & KEY_SELECT) {
		view_reset(v, TOP_W, PLOT_H);
		g->cur_x = 0;
		g->dirty = true;
		app_toast(a, "Vista inicial");
		app_mark_dirty(a);
	}
	// táctil: lista de funciones
	if (in->t_down && in->ty >= ROW_Y && in->ty < ROW_Y + GRAPH_SLOTS * ROW_H) {
		int i = (in->ty - ROW_Y) / ROW_H;
		GraphSlot *s = &a->cfg.slots[i];
		if (in->tx < 26) { s->color = (uint8_t)((s->color + 1) % 8); app_mark_dirty(a); }
		else if (in->tx < 50) { s->enabled = !s->enabled; g->dirty = true; app_mark_dirty(a); }
		else if (in->tx >= BOT_W - 40) { s->style = (uint8_t)((s->style + 1) % 3); app_mark_dirty(a); }
		else { g->sel = i; edit_slot(a, i); }
		g->sel = i;
	}
	if (in->t_down) toolbar_touch(a, in);
	if (g->dirty) resample(a);
}

static void draw_grid(const View2D *v)
{
	double xs = nice_step(v->xmax - v->xmin, 8), ys = nice_step(v->ymax - v->ymin, 5);
	char lab[24];
	// líneas
	int guard = 0;
	for (double x = ceil(v->xmin / xs) * xs; x <= v->xmax && guard < 60; x += xs, guard++) {
		float sx = (float)view_sx(v, x, TOP_W);
		gfx_rect(sx, PLOT_Y, 1, PLOT_H, COL_GRID);
	}
	guard = 0;
	for (double y = ceil(v->ymin / ys) * ys; y <= v->ymax && guard < 60; y += ys, guard++) {
		float sy = PLOT_Y + (float)view_sy(v, y, PLOT_H);
		gfx_rect(0, sy, TOP_W, 1, COL_GRID);
	}
	// ejes
	float ax = (float)view_sx(v, 0, TOP_W), ay = PLOT_Y + (float)view_sy(v, 0, PLOT_H);
	bool xaxis = v->ymin <= 0 && v->ymax >= 0, yaxis = v->xmin <= 0 && v->xmax >= 0;
	if (xaxis) gfx_rect(0, ay, TOP_W, 1.5f, COL_AXIS);
	if (yaxis) gfx_rect(ax, PLOT_Y, 1.5f, PLOT_H, COL_AXIS);
	// etiquetas (junto a los ejes o en el borde si no se ven)
	float ly = xaxis ? ay + 2 : SCR_H - 12;
	if (ly > SCR_H - 12) ly = SCR_H - 12;
	guard = 0;
	for (double x = ceil(v->xmin / xs) * xs; x <= v->xmax && guard < 60; x += xs, guard++) {
		if (fabs(x) < xs * 1e-6) continue;
		float sx = (float)view_sx(v, x, TOP_W);
		fmt_double(x, 4, lab, sizeof lab);
		gfx_rect(sx, ay - 2, 1, 5, COL_AXIS);
		gfx_text(sx, ly, 0.34f, COL_DIM, AL_CENTER, lab);
	}
	float lx = yaxis ? ax + 3 : 2;
	if (lx > TOP_W - 40) lx = TOP_W - 40;
	guard = 0;
	for (double y = ceil(v->ymin / ys) * ys; y <= v->ymax && guard < 60; y += ys, guard++) {
		if (fabs(y) < ys * 1e-6) continue;
		float sy = PLOT_Y + (float)view_sy(v, y, PLOT_H);
		if (sy < PLOT_Y + 4 || sy > SCR_H - 6) continue;
		fmt_double(y, 4, lab, sizeof lab);
		gfx_text(lx, sy - 6, 0.34f, COL_DIM, AL_LEFT, lab);
	}
	if (xaxis && yaxis) gfx_text(ax + 3, ay + 1, 0.34f, COL_DIM, AL_LEFT, "0");
}

static void draw_trace(const PlotTrace *t, u32 col, int style)
{
	float th = style == 1 ? 3.0f : 1.6f;
	for (int i = 0; i < t->n; i++) {
		const PlotPt *p = &t->pts[i];
		if (isnan(p->x)) continue;
		if (style == 2) {
			if (i % 2 == 0) gfx_rect(p->x - 1, PLOT_Y + p->y - 1, 2.2f, 2.2f, col);
			continue;
		}
		if (i + 1 < t->n && !isnan(t->pts[i + 1].x))
			gfx_line(p->x, PLOT_Y + p->y, t->pts[i + 1].x, PLOT_Y + t->pts[i + 1].y, th, col);
	}
}

// sombreado entre f y g en [a,b]: verde donde f > g, rojo donde f < g
static void draw_area_shade(App *a)
{
	Graph2DState *g = &a->g2;
	View2D *v = &a->cfg.view;
	double lo = fmin(g->area_a, g->area_b), hi = fmax(g->area_a, g->area_b);
	int c0 = (int)ceil(view_sx(v, lo, TOP_W)), c1 = (int)floor(view_sx(v, hi, TOP_W));
	if (c0 < 0) c0 = 0;
	if (c1 > TOP_W) c1 = TOP_W;
	for (int c = c0; c <= c1; c++) {
		float f = shade_f[c], h = shade_g[c];
		if (!isfinite(f) || !isfinite(h)) continue;
		float y1 = PLOT_Y + (float)view_sy(v, f, PLOT_H), y2 = PLOT_Y + (float)view_sy(v, h, PLOT_H);
		float top = fmaxf(PLOT_Y, fminf(y1, y2)), bot = fminf(SCR_H, fmaxf(y1, y2));
		if (bot <= top) continue;
		u32 col = f >= h ? RGBA(0x6D, 0xDC, 0x8B, 0x50) : RGBA(0xFF, 0x5F, 0x6E, 0x50);
		gfx_rect(c, top, 1, bot - top, col);
	}
}

// límites, intersecciones y resultado
static void draw_area_marks(App *a)
{
	Graph2DState *g = &a->g2;
	View2D *v = &a->cfg.view;
	const char *nm[2] = {"a", "b"};
	double lim[2] = {g->area_a, g->area_b};
	for (int k = 0; k < 2; k++) {
		float sx = (float)view_sx(v, lim[k], TOP_W);
		if (sx < 0 || sx > TOP_W) continue;
		for (float y = PLOT_Y; y < SCR_H; y += 8) gfx_rect(sx, y, 1, 4, COL_WARN);
		gfx_text(sx + 3, SCR_H - 26, TS_SMALL, COL_WARN, AL_LEFT, nm[k]);
	}
	for (int i = 0; i < g->nix; i++) {
		if (!isfinite(ix_y[i])) continue;
		float sx = (float)view_sx(v, g->ix[i], TOP_W), sy = PLOT_Y + (float)view_sy(v, ix_y[i], PLOT_H);
		if (sy < PLOT_Y || sy > SCR_H) continue;
		gfx_circle(sx, sy, 4, COL_BG);
		gfx_circle(sx, sy, 3, COL_TEXT);
	}
	// cuadro de resultado
	char l1[96], l2[96], n1[40], n2[40];
	int dg = a->cfg.s.digits;
	if (g->area_err) {
		snprintf(l1, sizeof l1, "No se puede calcular: %s", g->area.why ? g->area.why : g3_err_name(g->area_err));
		l2[0] = 0;
	} else {
		fmt_double(g->area.integral, dg, n1, sizeof n1);
		fmt_double(g->area.area, dg, n2, sizeof n2);
		snprintf(l1, sizeof l1, "Integral (a a b) = %s", n1);
		snprintf(l2, sizeof l2, "\xC3\x81rea = %s", n2);
	}
	float w = fmaxf(gfx_text_width(TS_SMALL, l1), gfx_text_width(TS_SMALL, l2)) + 14;
	if (w > TOP_W - 8) w = TOP_W - 8;
	float h = l2[0] ? 32 : 17;
	gfx_rect(4, PLOT_Y + 24, w, h, RGBA(0x0B, 0x0E, 0x14, 0xE0));
	gfx_rect(4, PLOT_Y + 24, 3, h, g->area_err ? COL_ERROR : COL_OK);
	gfx_text_fit(10, PLOT_Y + 25, TS_SMALL, g->area_err ? COL_ERROR : COL_TEXT, AL_LEFT, w - 10, l1);
	if (l2[0]) gfx_text(10, PLOT_Y + 40, TS_SMALL, COL_TEXT, AL_LEFT, l2);
}

void g2_draw_top(App *a)
{
	Graph2DState *g = &a->g2;
	View2D *v = &a->cfg.view;
	gfx_rect(0, PLOT_Y, TOP_W, PLOT_H, COL_BG);
	draw_grid(v);
	if (g->area_on) draw_area_shade(a);
	for (int i = 0; i < GRAPH_SLOTS; i++) {
		GraphSlot *s = &a->cfg.slots[i];
		if (!s->enabled || g->err[i] || !s->expr[0]) continue;
		draw_trace(&traces[i], GRAPH_COLORS[s->color & 7], s->style);
	}
	if (g->area_on) draw_area_marks(a);
	// cursor de trazado sobre la función seleccionada
	GraphSlot *sel = &a->cfg.slots[g->sel];
	char info[128];
	u32 sc = GRAPH_COLORS[sel->color & 7];
	if (g->cursor_on && sel->enabled && sel->expr[0] && !g->err[g->sel]) {
		double y = fx_eval(&g->prog[g->sel], g->cur_x, 0);
		float sx = (float)view_sx(v, g->cur_x, TOP_W);
		gfx_rect(sx, PLOT_Y, 1, PLOT_H, RGBA(0xFF, 0xFF, 0xFF, 0x30));
		char xs[32], ys[32];
		fmt_double(g->cur_x, 6, xs, sizeof xs);
		if (isfinite(y)) {
			float sy = PLOT_Y + (float)view_sy(v, y, PLOT_H);
			if (sy > PLOT_Y && sy < SCR_H) {
				gfx_rect(0, sy, TOP_W, 1, RGBA(0xFF, 0xFF, 0xFF, 0x30));
				gfx_circle(sx, sy, 4, COL_BG);
				gfx_circle(sx, sy, 3, sc);
			}
			fmt_double(y, 6, ys, sizeof ys);
			snprintf(info, sizeof info, "Y%d:  x = %s   y = %s", g->sel + 1, xs, ys);
		} else snprintf(info, sizeof info, "Y%d:  x = %s   y no definida", g->sel + 1, xs);
		float w = gfx_text_width(TS_SMALL, info) + 12;
		gfx_rect(4, PLOT_Y + 4, w, 17, RGBA(0x0B, 0x0E, 0x14, 0xD8));
		gfx_rect(4, PLOT_Y + 4, 3, 17, sc);
		gfx_text(10, PLOT_Y + 5, TS_SMALL, COL_TEXT, AL_LEFT, info);
	}
	// estado: errores de funciones y avisos de representación
	float ey = SCR_H - 14;
	for (int i = GRAPH_SLOTS - 1; i >= 0; i--) {
		GraphSlot *s = &a->cfg.slots[i];
		if (!s->enabled || !s->expr[0]) continue;
		char m[96] = "";
		u32 c = COL_WARN;
		if (g->err[i]) { snprintf(m, sizeof m, "Y%d: %s", i + 1, g->msg[i]); c = COL_ERROR; }
		else if (traces[i].defined == 0) snprintf(m, sizeof m, "Y%d: no definida en esta vista", i + 1);
		else if (traces[i].truncated) snprintf(m, sizeof m, "Y%d: muestreo limitado (funci\xC3\xB3n costosa)", i + 1);
		if (!m[0]) continue;
		float w = gfx_text_width(0.36f, m) + 10;
		gfx_rect(TOP_W - w - 4, ey - 1, w, 13, RGBA(0x0B, 0x0E, 0x14, 0xD8));
		gfx_text(TOP_W - 9, ey - 1, 0.36f, c, AL_RIGHT, m);
		ey -= 14;
	}
	// tiempo medido del último muestreo (para evaluar el rendimiento)
	char perf[48];
	snprintf(perf, sizeof perf, "muestreo %.1f ms, %ld eval.", g->last_us / 1000.0, g->last_evals);
	gfx_text(4, SCR_H - 13, 0.32f, COL_FAINT, AL_LEFT, perf);
	char title[96];
	snprintf(title, sizeof title, "Gr\xC3\xA1" "fica 2D   x:[%.3g, %.3g]  y:[%.3g, %.3g]", v->xmin, v->xmax, v->ymin, v->ymax);
	draw_status_bar(a, title);
}

static void draw_toolbar(App *a)
{
	static const char *const tools[TOOLS_N] = {"Zoom +", "Zoom -", "Inicio", "Ajustar Y", "x = ...", "\xC3\x81rea"};
	for (int b = 0; b < TOOLS_N; b++) {
		const char *lab = b == 5 && a->g2.area_on ? "Salir" : tools[b];
		u32 bg = b == 4 ? KEY_OP_BG : b == 5 ? (a->g2.area_on ? KEY_OP_BG : KEY_FN_BG) : KEY_CTL_BG;
		draw_button(2 + b * (TOOL_W + 2), TOOL_Y + 2, TOOL_W, 30, lab, bg, COL_TEXT, false);
	}
}

static void draw_area_panel(App *a)
{
	Graph2DState *g = &a->g2;
	char t[160], n[40];
	float hw = BOT_W / 2 - 2;
	// f y g
	const GraphSlot *sf = &a->cfg.slots[g->sel];
	gfx_rect(0, AR1, hw, 26, COL_PANEL2);
	gfx_round_rect(5, AR1 + 6, 12, 14, 3, GRAPH_COLORS[sf->color & 7]);
	snprintf(t, sizeof t, "f = Y%d: %s", g->sel + 1, sf->expr);
	gfx_text_fit(21, AR1 + 5, TS_SMALL, slot_ok(a, g->sel) ? COL_TEXT : COL_ERROR, AL_LEFT, hw - 24, t);
	gfx_rect(BOT_W / 2 + 2, AR1, hw, 26, COL_PANEL2);
	if (g->area_g >= 0) {
		const GraphSlot *sg = &a->cfg.slots[g->area_g];
		gfx_round_rect(BOT_W / 2 + 7, AR1 + 6, 12, 14, 3, GRAPH_COLORS[sg->color & 7]);
		snprintf(t, sizeof t, "g = Y%d: %s", g->area_g + 1, sg->expr);
	} else snprintf(t, sizeof t, "g = 0 (eje x)");
	gfx_text_fit(BOT_W / 2 + 23, AR1 + 5, TS_SMALL, COL_TEXT, AL_LEFT, hw - 24, t);
	// límites
	gfx_rect(0, AR2, hw, 26, COL_PANEL);
	fmt_double(g->area_a, 8, n, sizeof n);
	snprintf(t, sizeof t, "a = %s", n);
	gfx_text_fit(6, AR2 + 5, TS_NORMAL, g->area_pick == 0 ? COL_WARN : COL_TEXT, AL_LEFT, hw - 10, t);
	gfx_rect(BOT_W / 2 + 2, AR2, hw, 26, COL_PANEL);
	fmt_double(g->area_b, 8, n, sizeof n);
	snprintf(t, sizeof t, "b = %s", n);
	gfx_text_fit(BOT_W / 2 + 8, AR2 + 5, TS_NORMAL, g->area_pick == 1 ? COL_WARN : COL_TEXT, AL_LEFT, hw - 10, t);
	static const char *const bl[4] = {"a = cursor", "b = cursor", "< tramo", "tramo >"};
	for (int b = 0; b < 4; b++) draw_button(2 + b * (AR_BW + 2), AR3, AR_BW, 28, bl[b], KEY_CTL_BG, COL_TEXT, false);
	// resultados detallados
	float y = AR_RES;
	gfx_rect(0, y - 2, BOT_W, TOOL_Y - y, COL_BG2);
	if (g->area_err) {
		snprintf(t, sizeof t, "No se puede calcular: %s", g->area.why ? g->area.why : g3_err_name(g->area_err));
		gfx_text_fit(6, y, TS_SMALL, COL_ERROR, AL_LEFT, BOT_W - 12, t);
		gfx_text(6, y + 16, 0.36f, COL_DIM, AL_LEFT, "Cambia los l\xC3\xADmites para evitar polos o zonas no definidas.");
	} else {
		int dg = a->cfg.s.digits;
		fmt_double(g->area.integral, dg, n, sizeof n);
		snprintf(t, sizeof t, "Integral con signo  \xE2\x88\xAB(f-g)dx = %s", n);
		gfx_text_fit(6, y, TS_SMALL, COL_TEXT, AL_LEFT, BOT_W - 12, t);
		fmt_double(g->area.area, dg, n, sizeof n);
		snprintf(t, sizeof t, "\xC3\x81rea geom\xC3\xA9trica  \xE2\x88\xAB|f-g|dx = %s", n);
		gfx_text_fit(6, y + 15, TS_SMALL, COL_OK, AL_LEFT, BOT_W - 12, t);
		char e[24];
		fmt_double(g->area.err, 2, e, sizeof e);
		snprintf(t, sizeof t, "%d intersecc. en [a,b], %d tramos, error estimado %s, %d eval.", g->area.nx, g->area.pieces, e, g->area.evals);
		gfx_text_fit(6, y + 31, 0.36f, COL_DIM, AL_LEFT, BOT_W - 12, t);
		t[0] = 0;
		if (g->area.flags & AREA_LOW_PREC) snprintf(t + strlen(t), sizeof t - strlen(t), "Precisi\xC3\xB3n reducida (no alcanz\xC3\xB3 la tolerancia). ");
		if (g->area.flags & AREA_EQUAL) snprintf(t + strlen(t), sizeof t - strlen(t), "f = g en parte del intervalo. ");
		else if (g->area.flags & AREA_MANY_X) snprintf(t + strlen(t), sizeof t - strlen(t), "M\xC3\xA1s de %d intersecciones. ", AREA_MAX_X);
		if (g->area.flags & AREA_POLE) snprintf(t + strlen(t), sizeof t - strlen(t), "Hay un polo: revisa el resultado. ");
		if (!t[0]) snprintf(t, sizeof t, "Convergencia correcta (Gauss-Kronrod adaptativo).");
		gfx_text_fit(6, y + 45, 0.36f, t[0] && strncmp(t, "Conv", 4) ? COL_WARN : COL_DIM, AL_LEFT, BOT_W - 12, t);
	}
}

void g2_draw_bottom(App *a)
{
	Graph2DState *g = &a->g2;
	draw_tabs(a);
	if (g->area_on) {
		draw_area_panel(a);
		draw_toolbar(a);
		draw_hints("+:cursor  A:fijar a/b en el cursor  X/Y:zoom  B:salir del \xC3\xA1rea");
		return;
	}
	for (int i = 0; i < GRAPH_SLOTS; i++) {
		GraphSlot *s = &a->cfg.slots[i];
		float y = ROW_Y + i * ROW_H;
		bool selr = g->sel == i;
		gfx_rect(0, y, BOT_W, ROW_H - 2, selr ? COL_PANEL3 : COL_PANEL);
		if (selr) gfx_rect(0, y, 3, ROW_H - 2, COL_ACCENT);
		u32 col = GRAPH_COLORS[s->color & 7];
		gfx_round_rect(6, y + 5, 16, 14, 3, col);
		gfx_frame(29, y + 4, 16, 16, 1.5f, COL_DIM);
		if (s->enabled) gfx_rect(32, y + 7, 10, 10, COL_ACCENT);
		char lab[8];
		snprintf(lab, sizeof lab, "Y%d=", i + 1);
		gfx_text(50, y + 4, TS_SMALL, COL_DIM, AL_LEFT, lab);
		u32 tc = g->err[i] ? COL_ERROR : (s->enabled ? COL_TEXT : COL_FAINT);
		gfx_text_fit(76, y + 3, TS_NORMAL, tc, AL_LEFT, BOT_W - 76 - 44, s->expr[0] ? s->expr : "(vac\xC3\xAD" "a: toca para escribir)");
		gfx_text(BOT_W - 20, y + 6, 0.32f, COL_DIM, AL_CENTER, STYLE_NAMES[s->style % 3]);
	}
	draw_toolbar(a);
	draw_hints("Circle:mover +:cursor/funci\xC3\xB3n X/Y:zoom A:editar B:on/off SEL:inicio");
}

void g2_area_open(App *a)
{
	Graph2DState *g = &a->g2;
	app_set_mode(a, MODE_GRAPH2D);
	if (!g->compiled) compile_all(a);
	if (g->dirty) resample(a);
	if (!slot_ok(a, g->sel)) next_enabled(a, 1);
	if (!g->area_on) area_toggle(a);
}
