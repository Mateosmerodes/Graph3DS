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

void g2_invalidate(App *a)
{
	a->g2.compiled = false;
	a->g2.dirty = true;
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
	if (in->rep & KEY_DUP) next_enabled(a, -1);
	if (in->rep & KEY_DDOWN) next_enabled(a, 1);
	if (in->down & KEY_X) zoom(a, 0.5);
	if (in->down & KEY_Y) zoom(a, 2.0);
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
	// barra de herramientas
	float bw = (BOT_W - 12) / 5.0f;
	if (in->t_down && in->ty >= TOOL_Y && in->ty < TOOL_Y + 34) {
		int b = (int)((in->tx - 2) / (bw + 2));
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
		}
	}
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

void g2_draw_top(App *a)
{
	Graph2DState *g = &a->g2;
	View2D *v = &a->cfg.view;
	gfx_rect(0, PLOT_Y, TOP_W, PLOT_H, COL_BG);
	draw_grid(v);
	for (int i = 0; i < GRAPH_SLOTS; i++) {
		GraphSlot *s = &a->cfg.slots[i];
		if (!s->enabled || g->err[i] || !s->expr[0]) continue;
		draw_trace(&traces[i], GRAPH_COLORS[s->color & 7], s->style);
	}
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

void g2_draw_bottom(App *a)
{
	Graph2DState *g = &a->g2;
	draw_tabs(a);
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
	static const char *const tools[5] = {"Zoom +", "Zoom -", "Inicio", "Ajustar Y", "x = ..."};
	float bw = (BOT_W - 12) / 5.0f;
	for (int b = 0; b < 5; b++)
		draw_button(2 + b * (bw + 2), TOOL_Y + 2, bw, 30, tools[b], b == 4 ? KEY_OP_BG : KEY_CTL_BG, COL_TEXT, false);
	draw_hints("Circle:mover +:cursor/funci\xC3\xB3n X/Y:zoom A:editar B:on/off SEL:inicio");
}
