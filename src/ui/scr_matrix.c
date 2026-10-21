// Modo matrices: editor de A, B y C (guardadas como variables) y operaciones.
#include "ui/app.h"
#include "ui/theme.h"
#include "platform/gfx.h"
#include "core/format.h"
#include <stdio.h>
#include <string.h>

static const char *const NAMES[3] = {"A", "B", "C"};

#define SEL_Y 24
#define GRID_Y 52
#define GRID_H 112
#define OPS_Y 168

typedef struct { const char *label; const char *fmt; } Op;
static const Op OPS[10] = {
	{"det", "det(%s)"}, {"inv", "inv(%s)"}, {"trans", "trans(%s)"}, {"rref", "rref(%s)"}, {"rango", "rank(%s)"},
	{"A+B", "A+B"}, {"A-B", "A-B"}, {"A\xC3\x97" "B", "A*B"}, {"%s\xC2\xB2", "%s^2"}, {"A\xC2\xB7x=B", "linsolve(A,B)"},
};

static const Matrix *cur_matrix(App *a, int i)
{
	const Value *v = symtab_get_var(&a->st, NAMES[i]);
	return (v && v->kind == VAL_MAT) ? v->m : NULL;
}

static void ensure(App *a, int i)
{
	if (cur_matrix(a, i)) return;
	static const char *defaults[3] = {"[2,1;1,3]", "[1,0;0,1]", "[1,2,3;4,5,6;7,8,10]"};
	CalcResult r;
	char src[64];
	snprintf(src, sizeof src, "%s=%s", NAMES[i], defaults[i]);
	calc_execute(src, &a->cfg.s, &a->st, app_scratch(), &r);
}

void mat_enter(App *a)
{
	for (int i = 0; i < 3; i++) ensure(a, i);
	const Matrix *m = cur_matrix(a, a->mat.cur);
	if (m) {
		if (a->mat.sr >= m->rows) a->mat.sr = m->rows - 1;
		if (a->mat.sc >= m->cols) a->mat.sc = m->cols - 1;
	}
}

static void store(App *a, int i, Matrix *m)
{
	Value v = val_mat(m);
	if (symtab_set_var(&a->st, NAMES[i], &v) == E_OK) app_symbols_changed(a);
}

static void resize(App *a, int dr, int dc)
{
	MatState *s = &a->mat;
	const Matrix *m = cur_matrix(a, s->cur);
	if (!m) return;
	int r = m->rows + dr, c = m->cols + dc;
	if (r < 1 || c < 1 || r > G3_MAT_MAX || c > G3_MAT_MAX) return;
	Arena *ar = app_scratch();
	Matrix *n = mat_new(ar, r, c);
	if (!n) return;
	for (int i = 0; i < r && i < m->rows; i++)
		for (int j = 0; j < c && j < m->cols; j++) *mat_at(n, i, j) = *mat_cat(m, i, j);
	store(a, s->cur, n);
	if (s->sr >= r) s->sr = r - 1;
	if (s->sc >= c) s->sc = c - 1;
}

static void on_edit_cell(App *a, const char *text, int tag)
{
	int i = tag / 256, r = (tag / 16) % 16, c = tag % 16;
	CalcResult res;
	calc_execute(text, &a->cfg.s, &a->st, app_scratch(), &res);
	if (res.err) { app_toast(a, "%s", res.msg); return; }
	if (res.v.kind != VAL_NUM || res.v.n.kind == NUM_COMPLEX) { app_toast(a, "La celda debe ser un n\xC3\xBAmero real"); return; }
	Num val = res.v.n;
	const Matrix *m = cur_matrix(a, i);
	if (!m || r >= m->rows || c >= m->cols) return;
	Matrix *n = mat_clone(app_scratch(), m);
	if (!n) return;
	*mat_at(n, r, c) = val;
	store(a, i, n);
	// avanzar a la siguiente celda
	MatState *s = &a->mat;
	if (++s->sc >= m->cols) { s->sc = 0; if (++s->sr >= m->rows) s->sr = 0; }
}

static void edit_cell(App *a)
{
	MatState *s = &a->mat;
	const Matrix *m = cur_matrix(a, s->cur);
	if (!m) return;
	char t[48], v[96];
	fmt_num(mat_cat(m, s->sr, s->sc), &a->cfg.s, true, true, v, sizeof v);
	snprintf(t, sizeof t, "%s[%d,%d] =", NAMES[s->cur], s->sr + 1, s->sc + 1);
	edit_begin(a, t, v, on_edit_cell, s->cur * 256 + s->sr * 16 + s->sc);
	a->edit.scalar_hint = true;
	a->kb.page = 0;
}

static void run_op(App *a, int k)
{
	MatState *s = &a->mat;
	char src[64];
	snprintf(src, sizeof src, OPS[k].fmt, NAMES[s->cur]);
	CalcResult r;
	calc_execute(src, &a->cfg.s, &a->st, app_scratch(), &r);
	g3_strlcpy(s->title, src, sizeof s->title);
	s->has_res = true;
	s->res_err = r.err != E_OK;
	char hres[192] = "", happrox[48] = "";
	if (r.err) {
		g3_strlcpy(s->res_msg, r.msg, sizeof s->res_msg);
		g3_strlcpy(hres, r.msg, sizeof hres);
	} else {
		s->exact = r.exact;
		s->res_is_mat = r.v.kind == VAL_MAT;
		if (s->res_is_mat) {
			s->rr = r.v.m->rows;
			s->rc = r.v.m->cols;
			memcpy(s->res_m, r.v.m->e, sizeof(Num) * s->rr * s->rc);
		} else s->res_n = r.v.n;
		fmt_value(&r.v, &a->cfg.s, true, true, hres, sizeof hres);
		if (r.v.kind == VAL_NUM && r.exact && !num_is_int(&r.v.n, NULL)) fmt_num(&r.v.n, &a->cfg.s, true, false, happrox, sizeof happrox);
	}
	hist_add(&a->hist, src, hres, happrox, a->cfg.s.angle, !r.err && r.exact, r.err != E_OK, 0);
	app_mark_dirty(a);
}

void mat_update(App *a, const Input *in)
{
	MatState *s = &a->mat;
	const Matrix *m = cur_matrix(a, s->cur);
	if (!m) { mat_enter(a); return; }
	if (in->rep & KEY_DLEFT) s->sc = (s->sc + m->cols - 1) % m->cols;
	if (in->rep & KEY_DRIGHT) s->sc = (s->sc + 1) % m->cols;
	if (in->rep & KEY_DUP) s->sr = (s->sr + m->rows - 1) % m->rows;
	if (in->rep & KEY_DDOWN) s->sr = (s->sr + 1) % m->rows;
	if (in->down & KEY_A) { edit_cell(a); return; }
	if (in->down & KEY_B) {   // poner la celda a 0
		Matrix *n = mat_clone(app_scratch(), m);
		if (n) { *mat_at(n, s->sr, s->sc) = num_int(0); store(a, s->cur, n); }
	}
	if (in->down & KEY_Y) { s->cur = (s->cur + 1) % 3; mat_enter(a); }
	if (in->down & KEY_X) run_op(a, 0);   // determinante
	if (in->down & KEY_SELECT) run_op(a, 1);   // inversa
	if (!in->t_down) return;
	for (int i = 0; i < 3; i++)
		if (touch_in(in, 2 + i * 40, SEL_Y, 38, 26)) { s->cur = i; mat_enter(a); return; }
	if (touch_in(in, 132, SEL_Y, 28, 26)) resize(a, -1, 0);
	else if (touch_in(in, 186, SEL_Y, 28, 26)) resize(a, 1, 0);
	else if (touch_in(in, 228, SEL_Y, 28, 26)) resize(a, 0, -1);
	else if (touch_in(in, 290, SEL_Y, 28, 26)) resize(a, 0, 1);
	else if (in->ty >= GRID_Y && in->ty < GRID_Y + GRID_H) {
		float cw = (BOT_W - 8.0f) / m->cols, ch = (float)GRID_H / (m->rows > 4 ? m->rows : 4);
		int c = (int)((in->tx - 4) / cw), r = (int)((in->ty - GRID_Y) / ch);
		if (c >= 0 && c < m->cols && r >= 0 && r < m->rows) { s->sr = r; s->sc = c; edit_cell(a); }
	} else if (in->ty >= OPS_Y && in->ty < OPS_Y + 52) {
		int col = (in->tx - 2) / 63, row = (in->ty - OPS_Y) / 26;
		if (col >= 0 && col < 5) run_op(a, row * 5 + col);
	}
}

static void draw_matrix(App *a, const Num *e, int rows, int cols, float x, float y, float maxw, float maxh, int sel_r, int sel_c)
{
	char v[64];
	float sz = rows > 5 || cols > 5 ? 0.40f : TS_NORMAL;
	float ch = gfx_line_height(sz) + 3;
	if (ch * rows > maxh) ch = maxh / rows;
	float cw[G3_MAT_MAX] = {0}, tot = 0;
	for (int c = 0; c < cols; c++) {
		for (int r = 0; r < rows; r++) {
			fmt_num(&e[r * cols + c], &a->cfg.s, true, a->cfg.prefer_exact, v, sizeof v);
			float w = gfx_text_width(sz, v) + 14;
			if (w > cw[c]) cw[c] = w;
		}
		if (cw[c] > maxw / cols && tot + cw[c] > maxw) cw[c] = maxw / cols;
		tot += cw[c];
	}
	if (tot > maxw) {
		float f = maxw / tot;
		for (int c = 0; c < cols; c++) cw[c] *= f;
		tot = maxw;
	}
	float h = ch * rows;
	// corchetes
	gfx_rect(x, y, 2, h, COL_DIM);
	gfx_rect(x, y, 6, 2, COL_DIM);
	gfx_rect(x, y + h - 2, 6, 2, COL_DIM);
	gfx_rect(x + tot + 6, y, 2, h, COL_DIM);
	gfx_rect(x + tot + 2, y, 6, 2, COL_DIM);
	gfx_rect(x + tot + 2, y + h - 2, 6, 2, COL_DIM);
	float cx = x + 4;
	for (int c = 0; c < cols; c++) {
		for (int r = 0; r < rows; r++) {
			if (r == sel_r && c == sel_c) gfx_rect(cx, y + r * ch, cw[c], ch, COL_PANEL3);
			fmt_num(&e[r * cols + c], &a->cfg.s, true, a->cfg.prefer_exact, v, sizeof v);
			gfx_text_fit(cx + cw[c] / 2, y + r * ch + 1, sz, COL_TEXT, AL_CENTER, cw[c] - 4, v);
		}
		cx += cw[c];
	}
}

void mat_draw_top(App *a)
{
	MatState *s = &a->mat;
	draw_status_bar(a, "Matrices y vectores");
	const Matrix *m = cur_matrix(a, s->cur);
	char t[64];
	if (m) {
		snprintf(t, sizeof t, "%s  (%dx%d)", NAMES[s->cur], m->rows, m->cols);
		gfx_text(10, 22, TS_NORMAL, COL_ACCENT, AL_LEFT, t);
		draw_matrix(a, m->e, m->rows, m->cols, 14, 42, TOP_W - 30, 92, s->sr, s->sc);
	}
	gfx_rect(8, 140, TOP_W - 16, 1, COL_LINE);
	if (!s->has_res) {
		gfx_text(10, 148, TS_SMALL, COL_DIM, AL_LEFT, "Elige una operaci\xC3\xB3n en la pantalla t\xC3\xA1" "ctil.");
		gfx_text(10, 162, TS_SMALL, COL_DIM, AL_LEFT, "Las matrices A, B y C tambi\xC3\xA9n se usan en la calculadora.");
		return;
	}
	gfx_text(10, 144, TS_SMALL, COL_DIM, AL_LEFT, s->title);
	if (s->res_err) { gfx_text_fit(10, 160, TS_NORMAL, COL_ERROR, AL_LEFT, TOP_W - 20, s->res_msg); return; }
	gfx_text(TOP_W - 10, 144, TS_SMALL, s->exact ? COL_OK : COL_WARN, AL_RIGHT, s->exact ? "exacto" : "aproximado");
	if (s->res_is_mat) draw_matrix(a, s->res_m, s->rr, s->rc, 14, 160, TOP_W - 30, 76, -1, -1);
	else {
		char v[96], d[64];
		fmt_num(&s->res_n, &a->cfg.s, true, true, v, sizeof v);
		gfx_text_fit(20, 164, TS_HUGE, COL_TEXT, AL_LEFT, TOP_W - 40, v);
		if (s->exact && !num_is_int(&s->res_n, NULL)) {
			fmt_num(&s->res_n, &a->cfg.s, true, false, d, sizeof d);
			snprintf(v, sizeof v, "aprox. %s", d);
			gfx_text(20, 194, TS_NORMAL, COL_ACCENT, AL_LEFT, v);
		}
	}
}

void mat_draw_bottom(App *a)
{
	MatState *s = &a->mat;
	draw_tabs(a);
	for (int i = 0; i < 3; i++)
		draw_button(2 + i * 40, SEL_Y, 38, 26, NAMES[i], s->cur == i ? KEY_EXE_BG : KEY_CTL_BG, s->cur == i ? RGB(0x0B, 0x1A, 0x24) : COL_TEXT, false);
	const Matrix *m = cur_matrix(a, s->cur);
	char t[16];
	gfx_text(124, SEL_Y + 7, 0.36f, COL_DIM, AL_RIGHT, "fil");
	draw_button(132, SEL_Y, 28, 26, "-", KEY_CTL_BG, COL_TEXT, false);
	snprintf(t, sizeof t, "%d", m ? m->rows : 0);
	gfx_text(173, SEL_Y + 5, TS_NORMAL, COL_TEXT, AL_CENTER, t);
	draw_button(186, SEL_Y, 28, 26, "+", KEY_CTL_BG, COL_TEXT, false);
	gfx_text(226, SEL_Y + 7, 0.36f, COL_DIM, AL_RIGHT, "col");
	draw_button(228, SEL_Y, 28, 26, "-", KEY_CTL_BG, COL_TEXT, false);
	snprintf(t, sizeof t, "%d", m ? m->cols : 0);
	gfx_text(273, SEL_Y + 5, TS_NORMAL, COL_TEXT, AL_CENTER, t);
	draw_button(290, SEL_Y, 28, 26, "+", KEY_CTL_BG, COL_TEXT, false);
	if (m) {
		float cw = (BOT_W - 8.0f) / m->cols, ch = (float)GRID_H / (m->rows > 4 ? m->rows : 4);
		char v[64];
		for (int r = 0; r < m->rows; r++)
			for (int c = 0; c < m->cols; c++) {
				float x = 4 + c * cw, y = GRID_Y + r * ch;
				bool sel = r == s->sr && c == s->sc;
				gfx_rect(x + 1, y + 1, cw - 2, ch - 2, COL_PANEL2);
				if (sel) gfx_frame(x + 1, y + 1, cw - 2, ch - 2, 2, KEY_FOCUS);
				fmt_num(mat_cat(m, r, c), &a->cfg.s, true, true, v, sizeof v);
				float sz = ch < 20 ? 0.36f : TS_SMALL;
				gfx_text_fit(x + cw / 2, y + ch / 2 - gfx_line_height(sz) / 2, sz, COL_TEXT, AL_CENTER, cw - 6, v);
			}
	}
	for (int k = 0; k < 10; k++) {
		char lab[24];
		snprintf(lab, sizeof lab, OPS[k].label, NAMES[s->cur]);
		draw_button(2 + (k % 5) * 63, OPS_Y + (k / 5) * 26, 61, 24, lab, k < 5 ? KEY_FN_BG : KEY_OP_BG, COL_TEXT, false);
	}
	draw_hints("+:celda A:editar B:0 X:det SEL:inversa Y:A/B/C L/R:modo");
}
