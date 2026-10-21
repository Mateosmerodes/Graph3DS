// Modo ecuaciones: una ecuación en una variable o un sistema lineal n x n.
#include "ui/app.h"
#include "ui/theme.h"
#include "platform/gfx.h"
#include "core/format.h"
#include "math/matrix.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

static const char *const EXAMPLES[] = {
	"x^2 - 5x + 6 = 0", "2x + 3 = 7", "x^2 = 2", "x^2 + 2x + 5 = 0", "cos(x) = x",
	"x^3 - 2x - 5 = 0", "sin(x) = 1/2", "e^x = 3x",
};
static int example_i;
static const char *const SYS_VARS[SYS_MAX] = {"x", "y", "z", "w"};

static void solve_single(App *a)
{
	EqState *e = &a->eq;
	e->has_sol = false;
	e->msg[0] = 0;
	e->err = eq_solve_text(e->text, e->var, a->cfg.eq_lo, a->cfg.eq_hi, &a->cfg.s, &a->st, app_scratch(),
	                       &e->sol, e->msg, sizeof e->msg);
	if (!e->err) e->has_sol = true;
	else if (!e->msg[0]) g3_strlcpy(e->msg, g3_err_name(e->err), sizeof e->msg);
}

static bool cell_value(App *a, const char *src, Num *out, char *msg, size_t n)
{
	CalcResult r;
	calc_execute(src, &a->cfg.s, &a->st, app_scratch(), &r);
	if (r.err) { snprintf(msg, n, "'%s': %s", src, r.msg); return false; }
	if (r.v.kind != VAL_NUM || r.v.n.kind == NUM_COMPLEX) { snprintf(msg, n, "'%s' no es un n\xC3\xBAmero real", src); return false; }
	*out = r.v.n;
	return true;
}

static void solve_system(App *a)
{
	EqState *e = &a->eq;
	int n = e->n;
	e->sys_ok = false;
	e->sys_msg[0] = 0;
	// la arena se reinicia en cell_value: primero se leen todos los valores
	Num A[SYS_MAX][SYS_MAX], B[SYS_MAX];
	for (int r = 0; r < n; r++) {
		for (int c = 0; c < n; c++)
			if (!cell_value(a, e->cell[r][c], &A[r][c], e->sys_msg, sizeof e->sys_msg)) return;
		if (!cell_value(a, e->cell[r][n], &B[r], e->sys_msg, sizeof e->sys_msg)) return;
	}
	Arena *ar = app_scratch();
	Matrix *Am = mat_new(ar, n, n), *Bm = mat_new(ar, n, 1), *X = NULL;
	if (!Am || !Bm) { snprintf(e->sys_msg, sizeof e->sys_msg, "Sin memoria"); return; }
	for (int r = 0; r < n; r++) {
		for (int c = 0; c < n; c++) *mat_at(Am, r, c) = A[r][c];
		*mat_at(Bm, r, 0) = B[r];
	}
	G3Err err = mat_solve(ar, Am, Bm, &X);
	if (err == E_SINGULAR) {
		// distinguir sistema incompatible de indeterminado comparando rangos
		Matrix *Ab = (Matrix *)arena_alloc(ar, mat_bytes(n, n + 1));
		int ra = 0, rab = 0;
		if (Ab) {
			Ab->rows = (uint8_t)n; Ab->cols = (uint8_t)(n + 1);
			for (int r = 0; r < n; r++) {
				for (int c = 0; c < n; c++) *mat_at(Ab, r, c) = A[r][c];
				*mat_at(Ab, r, n) = B[r];
			}
			mat_rref(ar, Am, NULL, &ra);
			mat_rref(ar, Ab, NULL, &rab);
		}
		if (rab > ra) snprintf(e->sys_msg, sizeof e->sys_msg, "Sistema incompatible: sin soluci\xC3\xB3n (rango %d < %d)", ra, rab);
		else snprintf(e->sys_msg, sizeof e->sys_msg, "Sistema indeterminado: infinitas soluciones (rango %d)", ra);
		return;
	}
	if (err) { snprintf(e->sys_msg, sizeof e->sys_msg, "%s", g3_err_name(err)); return; }
	for (int i = 0; i < n; i++) e->sys_x[i] = X->e[i];
	e->sys_ok = true;
}

static void on_edit_eq(App *a, const char *text, int tag)
{
	(void)tag;
	g3_strlcpy(a->eq.text, text, sizeof a->eq.text);
	solve_single(a);
}

static void on_edit_var(App *a, const char *text, int tag)
{
	(void)tag;
	const char *s = text;
	while (*s == ' ') s++;
	if (!is_valid_name(s) || name_reserved(s)) { app_toast(a, "Nombre de variable no v\xC3\xA1lido"); return; }
	g3_strlcpy(a->eq.var, s, sizeof a->eq.var);
	solve_single(a);
}

static void on_edit_range(App *a, const char *text, int tag)
{
	(void)tag;
	int lo, hi;
	if (sscanf(text, "%d , %d", &lo, &hi) != 2 || lo >= hi || hi - lo > 100000) {
		app_toast(a, "Intervalo: dos enteros a,b con a < b");
		return;
	}
	a->cfg.eq_lo = lo;
	a->cfg.eq_hi = hi;
	app_mark_dirty(a);
	solve_single(a);
}

static void on_edit_cell(App *a, const char *text, int tag)
{
	int r = tag / 16, c = tag % 16;
	g3_strlcpy(a->eq.cell[r][c], text[0] ? text : "0", sizeof a->eq.cell[r][c]);
	a->eq.sys_ok = false;
	a->eq.sys_msg[0] = 0;
}

static void edit_cell(App *a, int r, int c)
{
	char t[48];
	if (c < a->eq.n) snprintf(t, sizeof t, "Coeficiente de %s en la ec. %d", SYS_VARS[c], r + 1);
	else snprintf(t, sizeof t, "T\xC3\xA9rmino independiente ec. %d", r + 1);
	edit_begin(a, t, a->eq.cell[r][c], on_edit_cell, r * 16 + c);
	a->edit.scalar_hint = true;
	a->kb.page = 0;
}

#define S_ROW1 24
#define S_ROW2 60
#define S_BTN 92

static float cell_w(int n) { return (BOT_W - 8.0f) / (n + 1); }
#define GRID_Y 62
#define CELL_H 28

void eq_update(App *a, const Input *in)
{
	EqState *e = &a->eq;
	if (in->down & KEY_SELECT) {   // alterna ecuación / sistema
		e->system = !e->system;
		return;
	}
	if (!e->system) {
		if (in->down & KEY_A) { edit_begin(a, "Ecuaci\xC3\xB3n", e->text, on_edit_eq, 0); a->kb.page = 0; return; }
		if (in->down & KEY_X) solve_single(a);
		if (!in->t_down) return;
		if (touch_in(in, 0, S_ROW1, BOT_W, 34)) { edit_begin(a, "Ecuaci\xC3\xB3n", e->text, on_edit_eq, 0); a->kb.page = 0; }
		else if (touch_in(in, 0, S_ROW2, 110, 28)) { edit_begin(a, "Variable inc\xC3\xB3gnita", e->var, on_edit_var, 0); a->kb.page = 3; }
		else if (touch_in(in, 112, S_ROW2, BOT_W - 112, 28)) {
			char t[48];
			snprintf(t, sizeof t, "%d,%d", a->cfg.eq_lo, a->cfg.eq_hi);
			edit_begin(a, "Intervalo de b\xC3\xBAsqueda num\xC3\xA9rica a,b", t, on_edit_range, 0);
			a->kb.page = 0;
		}
		else if (touch_in(in, 2, S_BTN, 104, 32)) solve_single(a);
		else if (touch_in(in, 108, S_BTN, 104, 32)) e->system = true;
		else if (touch_in(in, 214, S_BTN, 104, 32)) {
			example_i = (example_i + 1) % (int)(sizeof EXAMPLES / sizeof EXAMPLES[0]);
			g3_strlcpy(e->text, EXAMPLES[example_i], sizeof e->text);
			g3_strlcpy(e->var, "x", sizeof e->var);
			solve_single(a);
		}
		return;
	}
	// sistema lineal
	int n = e->n;
	if (in->rep & KEY_DLEFT) e->sc = (e->sc + n) % (n + 1);
	if (in->rep & KEY_DRIGHT) e->sc = (e->sc + 1) % (n + 1);
	if (in->rep & KEY_DUP) e->sr = (e->sr + n - 1) % n;
	if (in->rep & KEY_DDOWN) e->sr = (e->sr + 1) % n;
	if (in->down & KEY_A) { edit_cell(a, e->sr, e->sc); return; }
	if (in->down & KEY_X) solve_system(a);
	if (in->down & KEY_B) { g3_strlcpy(e->cell[e->sr][e->sc], "0", sizeof e->cell[0][0]); e->sys_ok = false; }
	if (!in->t_down) return;
	if (touch_in(in, 2, S_ROW1, 34, 30) && n > 2) { e->n--; e->sr = 0; e->sc = 0; e->sys_ok = false; }
	else if (touch_in(in, 76, S_ROW1, 34, 30) && n < SYS_MAX) { e->n++; e->sys_ok = false; }
	else if (touch_in(in, 116, S_ROW1, 96, 30)) solve_system(a);
	else if (touch_in(in, 216, S_ROW1, 102, 30)) e->system = false;
	else if (in->ty >= GRID_Y + 14 && in->ty < GRID_Y + 14 + n * CELL_H) {
		int r = (in->ty - GRID_Y - 14) / CELL_H;
		int c = (int)((in->tx - 4) / cell_w(n));
		if (c >= 0 && c <= n && r >= 0 && r < n) { e->sr = r; e->sc = c; edit_cell(a, r, c); }
	}
}

static void root_text(App *a, const EqRoot *r, char *buf, size_t n)
{
	char re[80], im[80];
	fmt_num(&r->re, &a->cfg.s, true, true, re, sizeof re);
	if (!r->complex) { snprintf(buf, n, "%s", re); return; }
	Num aim = r->im;
	bool neg = num_sign(&aim) < 0;
	if (neg) num_neg(&aim, &aim);
	fmt_num(&aim, &a->cfg.s, true, true, im, sizeof im);
	bool unit = !strcmp(im, "1");
	if (num_is_zero(&r->re)) snprintf(buf, n, "%s%si", neg ? "-" : "", unit ? "" : im);
	else snprintf(buf, n, "%s %s %si", re, neg ? "-" : "+", unit ? "" : im);
}

static void draw_single_top(App *a)
{
	EqState *e = &a->eq;
	gfx_text(10, 24, TS_SMALL, COL_DIM, AL_LEFT, "Ecuaci\xC3\xB3n");
	gfx_text_fit(10, 38, TS_LARGE, COL_TEXT, AL_LEFT, TOP_W - 20, e->text);
	char line[160];
	if (e->err) {
		gfx_text_fit(10, 70, TS_NORMAL, COL_ERROR, AL_LEFT, TOP_W - 20, e->msg);
		return;
	}
	if (!e->has_sol) {
		gfx_text(10, 70, TS_SMALL, COL_DIM, AL_LEFT, "Pulsa X o \"Resolver\" para calcular.");
		return;
	}
	EqSolution *s = &e->sol;
	snprintf(line, sizeof line, "M\xC3\xA9todo: %s", s->method);
	gfx_text_fit(10, 64, TS_SMALL, COL_ACCENT, AL_LEFT, TOP_W - 20, line);
	float y = 84;
	if (s->status == EQ_ALL_X || s->status == EQ_NO_SOLUTION || s->status == EQ_NONE_FOUND) {
		gfx_text_fit(10, y, TS_NORMAL, s->status == EQ_ALL_X ? COL_OK : COL_WARN, AL_LEFT, TOP_W - 20, s->note);
		return;
	}
	for (int i = 0; i < s->nroots && y < SCR_H - 30; i++) {
		const EqRoot *r = &s->roots[i];
		char v[128];
		root_text(a, r, v, sizeof v);
		bool show_exact = r->exact;
		snprintf(line, sizeof line, "%s%s%d %s %s", e->var, s->nroots > 1 ? "" : "", i + 1,
		         show_exact ? "=" : "= aprox.", v);
		if (s->nroots == 1) snprintf(line, sizeof line, "%s %s %s", e->var, show_exact ? "=" : "= aprox.", v);
		gfx_text_fit(18, y, TS_LARGE, COL_TEXT, AL_LEFT, TOP_W - 120, line);
		const char *tag = r->exact ? "exacta" : "aproximada";
		gfx_text(TOP_W - 10, y + 4, TS_SMALL, r->exact ? COL_OK : COL_WARN, AL_RIGHT, tag);
		y += 21;
		if (r->exact && (!num_is_rational(&r->re) || r->complex) && !(r->complex && num_is_zero(&r->re) && 0)) {
			char d[96];
			if (!r->complex) {
				fmt_num(&r->re, &a->cfg.s, true, false, d, sizeof d);
				snprintf(line, sizeof line, "aprox. %s", d);
				gfx_text(30, y - 2, TS_SMALL, COL_DIM, AL_LEFT, line);
				y += 13;
			}
		} else if (!r->exact) {
			char rs[24];
			fmt_double(r->residual, 2, rs, sizeof rs);
			snprintf(line, sizeof line, "residuo |f| = %s", rs);
			gfx_text(30, y - 2, 0.36f, COL_FAINT, AL_LEFT, line);
			y += 12;
		}
	}
	if (s->note[0]) gfx_text_fit(10, SCR_H - 16, TS_SMALL, COL_WARN, AL_LEFT, TOP_W - 20, s->note);
}

static void draw_system_top(App *a)
{
	EqState *e = &a->eq;
	int n = e->n;
	gfx_text(10, 22, TS_SMALL, COL_DIM, AL_LEFT, "Sistema lineal");
	float y = 38;
	char line[200];
	for (int r = 0; r < n; r++) {
		size_t L = 0;
		line[0] = 0;
		for (int c = 0; c < n; c++)
			L += (size_t)snprintf(line + L, sizeof line - L, "%s(%s)%s", c ? " + " : "", e->cell[r][c], SYS_VARS[c]);
		snprintf(line + L, sizeof line - L, " = %s", e->cell[r][n]);
		gfx_text_fit(14, y, TS_NORMAL, COL_TEXT, AL_LEFT, TOP_W - 24, line);
		y += 18;
	}
	y += 8;
	gfx_rect(10, y, TOP_W - 20, 1, COL_LINE);
	y += 6;
	if (e->sys_msg[0]) { gfx_text_fit(10, y, TS_NORMAL, COL_WARN, AL_LEFT, TOP_W - 20, e->sys_msg); return; }
	if (!e->sys_ok) { gfx_text(10, y, TS_SMALL, COL_DIM, AL_LEFT, "Pulsa X o \"Resolver\" para calcular."); return; }
	gfx_text(10, y, TS_SMALL, COL_ACCENT, AL_LEFT, "M\xC3\xA9todo: eliminaci\xC3\xB3n de Gauss-Jordan (exacta con fracciones)");
	y += 18;
	for (int i = 0; i < n; i++) {
		char v[96];
		bool ex = e->sys_x[i].kind == NUM_EXACT;
		fmt_num(&e->sys_x[i], &a->cfg.s, true, true, v, sizeof v);
		snprintf(line, sizeof line, "%s %s %s", SYS_VARS[i], ex ? "=" : "= aprox.", v);
		gfx_text_fit(20, y, TS_LARGE, COL_TEXT, AL_LEFT, TOP_W - 120, line);
		gfx_text(TOP_W - 10, y + 4, TS_SMALL, ex ? COL_OK : COL_WARN, AL_RIGHT, ex ? "exacta" : "aproximada");
		y += 22;
	}
}

void eq_draw_top(App *a)
{
	draw_status_bar(a, a->eq.system ? "Ecuaciones: sistema lineal" : "Ecuaciones");
	if (a->eq.system) draw_system_top(a);
	else draw_single_top(a);
}

void eq_draw_bottom(App *a)
{
	EqState *e = &a->eq;
	draw_tabs(a);
	if (!e->system) {
		gfx_rect(0, S_ROW1, BOT_W, 34, COL_PANEL2);
		gfx_text(6, S_ROW1 + 1, 0.34f, COL_DIM, AL_LEFT, "Ecuaci\xC3\xB3n (toca o A para editar)");
		gfx_text_fit(8, S_ROW1 + 14, TS_NORMAL, COL_TEXT, AL_LEFT, BOT_W - 16, e->text);
		char t[64];
		gfx_rect(0, S_ROW2, 110, 28, COL_PANEL);
		snprintf(t, sizeof t, "Variable: %s", e->var);
		gfx_text(8, S_ROW2 + 6, TS_SMALL, COL_TEXT, AL_LEFT, t);
		gfx_rect(112, S_ROW2, BOT_W - 112, 28, COL_PANEL);
		snprintf(t, sizeof t, "B\xC3\xBAsqueda num\xC3\xA9rica en [%d, %d]", a->cfg.eq_lo, a->cfg.eq_hi);
		gfx_text_fit(118, S_ROW2 + 6, TS_SMALL, COL_TEXT, AL_LEFT, BOT_W - 124, t);
		draw_button(2, S_BTN, 104, 32, "Resolver", KEY_EXE_BG, RGB(0x0B, 0x1A, 0x24), false);
		draw_button(108, S_BTN, 104, 32, "Sistema lineal", KEY_CTL_BG, COL_TEXT, false);
		draw_button(214, S_BTN, 104, 32, "Ejemplo", KEY_FN_BG, COL_TEXT, false);
		float y = 132;
		gfx_text(8, y, 0.38f, COL_DIM, AL_LEFT, "Grado 1 y 2: soluci\xC3\xB3n exacta (fracciones y raices).");
		gfx_text(8, y + 14, 0.38f, COL_DIM, AL_LEFT, "Otras: muestreo + bisecci\xC3\xB3n + Newton en el intervalo.");
		gfx_text(8, y + 28, 0.38f, COL_DIM, AL_LEFT, "Sin '=' se resuelve expr = 0.  Ej.: x^3-x-1");
		gfx_text(8, y + 42, 0.38f, COL_DIM, AL_LEFT, "Se descartan polos (p.ej. tan(x)) como falsas raices.");
		draw_hints("A:editar  X:resolver  SELECT:sistema lineal  L/R:modo  START:men\xC3\xBA");
		return;
	}
	int n = e->n;
	draw_button(2, S_ROW1, 34, 30, "-", KEY_CTL_BG, COL_TEXT, false);
	char t[32];
	snprintf(t, sizeof t, "%dx%d", n, n);
	gfx_text(56, S_ROW1 + 7, TS_NORMAL, COL_TEXT, AL_CENTER, t);
	draw_button(76, S_ROW1, 34, 30, "+", KEY_CTL_BG, COL_TEXT, false);
	draw_button(116, S_ROW1, 96, 30, "Resolver", KEY_EXE_BG, RGB(0x0B, 0x1A, 0x24), false);
	draw_button(216, S_ROW1, 102, 30, "Ecuaci\xC3\xB3n \xC3\xBAnica", KEY_CTL_BG, COL_TEXT, false);
	float cw = cell_w(n);
	for (int c = 0; c <= n; c++)
		gfx_text(4 + c * cw + cw / 2, GRID_Y, 0.38f, c < n ? COL_ACCENT : COL_ORANGE, AL_CENTER, c < n ? SYS_VARS[c] : "=");
	for (int r = 0; r < n; r++)
		for (int c = 0; c <= n; c++) {
			float x = 4 + c * cw, y = GRID_Y + 14 + r * CELL_H;
			bool s = r == e->sr && c == e->sc;
			gfx_rect(x + 1, y + 1, cw - 2, CELL_H - 2, c < n ? COL_PANEL2 : COL_PANEL3);
			if (s) gfx_frame(x + 1, y + 1, cw - 2, CELL_H - 2, 2, KEY_FOCUS);
			gfx_text_fit(x + cw / 2, y + 6, TS_SMALL, COL_TEXT, AL_CENTER, cw - 6, e->cell[r][c]);
		}
	draw_hints("+:celda  A:editar  B:poner 0  X:resolver  SELECT:ecuaci\xC3\xB3n \xC3\xBAnica");
}
