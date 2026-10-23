// Modo matrices (estilo Casio fx-991SP CW): matrices A..F con celdas que pueden
// contener expresiones (también símbolos libres). Cada matriz se guarda como
// definición diferida "A := [...]": se reevalúa con las variables globales.
#include "ui/app.h"
#include "ui/theme.h"
#include "platform/gfx.h"
#include "core/format.h"
#include "math/eigen.h"
#include <stdio.h>
#include <string.h>

#define SEL_Y 24
#define DIM_Y 50
#define GRID_Y 74
#define GRID_H 84
#define OPS_Y 160
#define OPS_ROWS 2
#define OPS_COLS 6

typedef struct { const char *label; const char *fmt; } Op;
// %1$s = matriz actual, %2$s = segundo operando (se sustituyen a mano)
static const Op OPS[OPS_ROWS * OPS_COLS] = {
	{"det", "det(X)"}, {"inv", "inv(X)"}, {"trans", "trans(X)"}, {"rref", "rref(X)"}, {"rango", "rank(X)"}, {"P(\xCE\xBB)", "charpoly(X)"},
	{"propios", NULL}, {"X+Y", "X+Y"}, {"X-Y", "X-Y"}, {"X\xC3\x97Y", "X*Y"}, {"X\xC2\xB2", "X^2"}, {"X\xC2\xB7v=Y", "linsolve(X,Y)"},
};

static EigenResult eig;

// caché de la matriz actual evaluada (para dibujarla)
static struct {
	bool valid;
	int rows, cols;
	char cell[MAT_UI_MAX * MAT_UI_MAX][MAT_CELL];
	bool symbolic;
	char err[96];
} disp;

static char name_of(int i) { return (char)('A' + i); }

// ------------------------------------------------------------------ celdas (texto de la definición)

static bool get_cells(App *a, int idx, int *rows, int *cols, char cells[][MAT_CELL])
{
	char nm[2] = {name_of(idx), 0};
	const UFunc *f = symtab_get_func(&a->st, nm);
	if (f && f->np == 0 && f->body && f->body->type == N_MAT && f->body->rows <= MAT_UI_MAX && f->body->cols <= MAT_UI_MAX) {
		*rows = f->body->rows;
		*cols = f->body->cols;
		for (int i = 0; i < f->body->nk; i++)
			if (!ast_print(f->body->k[i], cells[i], MAT_CELL)) g3_strlcpy(cells[i], "?", MAT_CELL);
		return true;
	}
	const Value *v = symtab_get_var(&a->st, nm);
	if (v && v->kind == VAL_MAT && v->m->rows <= MAT_UI_MAX && v->m->cols <= MAT_UI_MAX) {
		*rows = v->m->rows;
		*cols = v->m->cols;
		for (int i = 0; i < v->m->rows * v->m->cols; i++) fmt_num_store(&v->m->e[i], cells[i], MAT_CELL);
		return true;
	}
	return false;
}

static bool set_cells(App *a, int idx, int rows, int cols, char cells[][MAT_CELL])
{
	char src[G3_EXPR_MAX + 1];
	size_t L = 0;
	src[L++] = '[';
	for (int r = 0; r < rows; r++)
		for (int c = 0; c < cols; c++) {
			const char *t = cells[r * cols + c][0] ? cells[r * cols + c] : "0";
			int w = snprintf(src + L, sizeof src - L, "%s%s", c ? "," : (r ? ";" : ""), t);
			if (w < 0 || (size_t)w >= sizeof src - L - 2) { app_toast(a, "Matriz demasiado larga (m\xC3\xA1x. %d caracteres)", G3_EXPR_MAX); return false; }
			L += (size_t)w;
		}
	src[L++] = ']';
	src[L] = 0;
	char nm[2] = {name_of(idx), 0}, msg[96];
	G3Err e = symtab_def_func(&a->st, nm, 0, NULL, src, msg, sizeof msg);
	if (e) { app_toast(a, "%s", msg[0] ? msg : g3_err_name(e)); return false; }
	app_symbols_changed(a);
	disp.valid = false;
	return true;
}

static void ensure(App *a, int idx)
{
	int r, c;
	static char cells[MAT_UI_MAX * MAT_UI_MAX][MAT_CELL];
	if (get_cells(a, idx, &r, &c, cells)) return;
	static const char *defaults[MAT_NAMES] = {"2,1,1,3", "1,0,0,1", "1,2,3,4", "0,1,1,0", "1,1,0,1", "a,b,c,d"};
	char tmp[64];
	g3_strlcpy(tmp, defaults[idx], sizeof tmp);
	int k = 0;
	for (char *t = strtok(tmp, ","); t && k < 4; t = strtok(NULL, ",")) g3_strlcpy(cells[k++], t, MAT_CELL);
	set_cells(a, idx, 2, 2, cells);
}

// evalúa un texto sin efectos (no toca Ans ni variables)
static G3Err eval_text(App *a, const char *src, Value *out, char *msg, size_t msgn)
{
	Arena *ar = app_scratch();
	ParseEnv env = {0};
	env.is_known = symtab_is_known;
	env.ud = &a->st;
	ParseResult pr;
	Node *n = parse_expr(src, &env, ar, &pr);
	if (!n) { snprintf(msg, msgn, "%s", pr.msg); return pr.err ? pr.err : E_SYNTAX; }
	EvalCtx c;
	eval_init(&c, &a->cfg.s, &a->st, ar);
	*out = eval_node(&c, n);
	if (c.err) { snprintf(msg, msgn, "%s", c.msg[0] ? c.msg : g3_err_name(c.err)); return c.err; }
	return E_OK;
}

static void refresh(App *a)
{
	MatState *s = &a->mat;
	char nm[2] = {name_of(s->cur), 0};
	Value v;
	disp.err[0] = 0;
	disp.valid = true;
	if (eval_text(a, nm, &v, disp.err, sizeof disp.err)) { disp.rows = disp.cols = 0; return; }
	disp.symbolic = v.kind == VAL_SMAT;
	if (v.kind == VAL_MAT) {
		disp.rows = v.m->rows; disp.cols = v.m->cols;
		for (int i = 0; i < disp.rows * disp.cols; i++) fmt_num(&v.m->e[i], &a->cfg.s, true, a->cfg.prefer_exact, disp.cell[i], MAT_CELL);
	} else if (v.kind == VAL_SMAT) {
		disp.rows = v.sm->rows; disp.cols = v.sm->cols;
		for (int i = 0; i < disp.rows * disp.cols; i++)
			if (!ast_print(v.sm->e[i], disp.cell[i], MAT_CELL)) g3_strlcpy(disp.cell[i], "...", MAT_CELL);
	} else {
		disp.rows = disp.cols = 0;
		snprintf(disp.err, sizeof disp.err, "%s no es una matriz", nm);
	}
}

void mat_enter(App *a)
{
	for (int i = 0; i < MAT_NAMES; i++) ensure(a, i);
	if (a->mat.other == a->mat.cur && MAT_NAMES > 1) a->mat.other = (a->mat.cur + 1) % MAT_NAMES;
	int r, c;
	static char cells[MAT_UI_MAX * MAT_UI_MAX][MAT_CELL];
	if (get_cells(a, a->mat.cur, &r, &c, cells)) {
		if (a->mat.sr >= r) a->mat.sr = r - 1;
		if (a->mat.sc >= c) a->mat.sc = c - 1;
	}
	disp.valid = false;
}

static void resize(App *a, int dr, int dc)
{
	MatState *s = &a->mat;
	static char cells[MAT_UI_MAX * MAT_UI_MAX][MAT_CELL], nc[MAT_UI_MAX * MAT_UI_MAX][MAT_CELL];
	int r, c;
	if (!get_cells(a, s->cur, &r, &c, cells)) return;
	int R = r + dr, C = c + dc;
	if (R < 1 || C < 1 || R > MAT_UI_MAX || C > MAT_UI_MAX) {
		app_toast(a, "Tama\xC3\xB1o entre 1x1 y %dx%d", MAT_UI_MAX, MAT_UI_MAX);
		return;
	}
	for (int i = 0; i < R; i++)
		for (int j = 0; j < C; j++)
			g3_strlcpy(nc[i * C + j], (i < r && j < c) ? cells[i * c + j] : "0", MAT_CELL);
	set_cells(a, s->cur, R, C, nc);
	if (s->sr >= R) s->sr = R - 1;
	if (s->sc >= C) s->sc = C - 1;
}

static void on_edit_cell(App *a, const char *text, int tag)
{
	int i = tag / 256, r = (tag / 16) % 16, c = tag % 16;
	static char cells[MAT_UI_MAX * MAT_UI_MAX][MAT_CELL];
	int R, C;
	if (!get_cells(a, i, &R, &C, cells) || r >= R || c >= C) return;
	if (strlen(text) >= MAT_CELL) { app_toast(a, "Celda demasiado larga (m\xC3\xA1x. %d)", MAT_CELL - 1); return; }
	// se comprueba que la celda es una expresión válida antes de guardarla
	ParseEnv env = {0};
	env.is_known = symtab_is_known;
	env.ud = &a->st;
	ParseResult pr;
	if (!parse_expr(text[0] ? text : "0", &env, app_scratch(), &pr)) { app_toast(a, "Celda: %s", pr.msg); return; }
	g3_strlcpy(cells[r * C + c], text[0] ? text : "0", MAT_CELL);
	if (!set_cells(a, i, R, C, cells)) return;
	MatState *s = &a->mat;
	if (++s->sc >= C) { s->sc = 0; if (++s->sr >= R) s->sr = 0; }
}

static void edit_cell(App *a)
{
	MatState *s = &a->mat;
	static char cells[MAT_UI_MAX * MAT_UI_MAX][MAT_CELL];
	int R, C;
	if (!get_cells(a, s->cur, &R, &C, cells)) return;
	char t[48];
	snprintf(t, sizeof t, "%c[%d,%d] =", name_of(s->cur), s->sr + 1, s->sc + 1);
	edit_begin(a, t, cells[s->sr * C + s->sc], on_edit_cell, s->cur * 256 + s->sr * 16 + s->sc);
	g3_strlcpy(a->edit.help, "N\xC3\xBAmero, expresi\xC3\xB3n o s\xC3\xADmbolo (a, b, x...)", sizeof a->edit.help);
	a->kb.page = 0;
}

// ------------------------------------------------------------------ operaciones

static void op_source(const char *fmt, char X, char Y, char *out, size_t n)
{
	size_t L = 0;
	for (const char *p = fmt; *p && L + 1 < n; p++) out[L++] = *p == 'X' ? X : (*p == 'Y' ? Y : *p);
	out[L] = 0;
}

static void run_eigen(App *a)
{
	MatState *s = &a->mat;
	char nm[2] = {name_of(s->cur), 0};
	Value v;
	snprintf(s->title, sizeof s->title, "valores y vectores propios de %s", nm);
	s->has_res = true;
	s->res_err = false;
	if (eval_text(a, nm, &v, s->res_msg, sizeof s->res_msg)) { s->res_err = true; return; }
	if (v.kind != VAL_MAT) {
		s->res_err = true;
		snprintf(s->res_msg, sizeof s->res_msg, "Requiere una matriz num\xC3\xA9rica (usa P(\xCE\xBB) con s\xC3\xADmbolos)");
		return;
	}
	static uint8_t mbuf[4096];
	Matrix *m = (Matrix *)mbuf;
	memcpy(m, v.m, mat_bytes(v.m->rows, v.m->cols));
	G3Err e = eigen_compute(app_scratch(), &a->cfg.s, m, &eig, s->res_msg, sizeof s->res_msg);
	if (e) { s->res_err = true; if (!s->res_msg[0]) g3_strlcpy(s->res_msg, g3_err_name(e), sizeof s->res_msg); return; }
	s->res_kind = 2;
	s->exact = !eig.any_numeric;
	s->eig_scroll = 0;
	// resumen en el historial
	char summary[192] = "";
	size_t L = 0;
	for (int i = 0; i < eig.count && L < 160; i++) {
		char t[64];
		fmt_root(&eig.v[i].re, &eig.v[i].re2, &eig.v[i].im, eig.v[i].complex, &a->cfg.s, true, t, sizeof t);
		L += (size_t)snprintf(summary + L, sizeof summary - L, "%s%s", i ? ", " : "", t);
	}
	char expr[32];
	snprintf(expr, sizeof expr, "eigvals(%s)", nm);
	hist_add(&a->hist, expr, summary, "", a->cfg.s.angle, s->exact, false, 0);
	app_mark_dirty(a);
}

static void run_op(App *a, int k)
{
	MatState *s = &a->mat;
	if (!OPS[k].fmt) { run_eigen(a); return; }
	char src[64];
	op_source(OPS[k].fmt, name_of(s->cur), name_of(s->other), src, sizeof src);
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
		if (r.v.kind == VAL_MAT || r.v.kind == VAL_SMAT) {
			s->res_kind = 1;
			s->rr = r.v.kind == VAL_MAT ? r.v.m->rows : r.v.sm->rows;
			s->rc = r.v.kind == VAL_MAT ? r.v.m->cols : r.v.sm->cols;
			for (int i = 0; i < s->rr * s->rc && i < MAT_UI_MAX * MAT_UI_MAX; i++) {
				if (r.v.kind == VAL_MAT) fmt_num(&r.v.m->e[i], &a->cfg.s, true, a->cfg.prefer_exact, s->res_cell[i], MAT_CELL);
				else if (!ast_print(r.v.sm->e[i], s->res_cell[i], MAT_CELL)) g3_strlcpy(s->res_cell[i], "...", MAT_CELL);
			}
		} else {
			s->res_kind = 0;
			fmt_value(&r.v, &a->cfg.s, true, a->cfg.prefer_exact, s->res_scalar, sizeof s->res_scalar);
		}
		fmt_value(&r.v, &a->cfg.s, true, true, hres, sizeof hres);
		if (r.v.kind == VAL_NUM && r.exact && !num_is_int(&r.v.n, NULL)) fmt_num(&r.v.n, &a->cfg.s, true, false, happrox, sizeof happrox);
	}
	hist_add(&a->hist, src, hres, happrox, a->cfg.s.angle, !r.err && r.exact, r.err != E_OK, 0);
	app_mark_dirty(a);
}

// ------------------------------------------------------------------ actualización

void mat_update(App *a, const Input *in)
{
	MatState *s = &a->mat;
	static char cells[MAT_UI_MAX * MAT_UI_MAX][MAT_CELL];
	int R, C;
	if (!get_cells(a, s->cur, &R, &C, cells)) { mat_enter(a); return; }
	// las variables globales pueden cambiar (sustitución en las celdas): se
	// reevalúa la vista de la matriz con frecuencia moderada
	if (!disp.valid || a->frame % 30 == 0) refresh(a);
	if (in->rep & KEY_DLEFT) s->sc = (s->sc + C - 1) % C;
	if (in->rep & KEY_DRIGHT) s->sc = (s->sc + 1) % C;
	if (in->rep & KEY_DUP) s->sr = (s->sr + R - 1) % R;
	if (in->rep & KEY_DDOWN) s->sr = (s->sr + 1) % R;
	if (in->down & KEY_A) { edit_cell(a); return; }
	if (in->down & KEY_B) {   // poner la celda a 0
		g3_strlcpy(cells[s->sr * C + s->sc], "0", MAT_CELL);
		set_cells(a, s->cur, R, C, cells);
	}
	if (in->down & KEY_Y) { s->cur = (s->cur + 1) % MAT_NAMES; mat_enter(a); return; }
	if (in->down & KEY_X) run_op(a, 0);        // determinante
	if (in->down & KEY_SELECT) run_op(a, 1);   // inversa
	if (s->res_kind == 2 && (in->cy > 100 || in->cy < -100) && (a->frame % 6) == 0) {
		s->eig_scroll += in->cy > 0 ? -1 : 1;
		if (s->eig_scroll < 0) s->eig_scroll = 0;
		if (s->eig_scroll > eig.count - 1) s->eig_scroll = eig.count > 0 ? eig.count - 1 : 0;
	}
	if (!in->t_down) return;
	for (int i = 0; i < MAT_NAMES; i++)
		if (touch_in(in, 2 + i * 36, SEL_Y, 34, 24)) { s->cur = i; mat_enter(a); return; }
	if (touch_in(in, 222, SEL_Y, 96, 24)) {
		do { s->other = (s->other + 1) % MAT_NAMES; } while (s->other == s->cur);
		return;
	}
	if (touch_in(in, 52, DIM_Y, 30, 22)) resize(a, -1, 0);
	else if (touch_in(in, 112, DIM_Y, 30, 22)) resize(a, 1, 0);
	else if (touch_in(in, 212, DIM_Y, 30, 22)) resize(a, 0, -1);
	else if (touch_in(in, 272, DIM_Y, 30, 22)) resize(a, 0, 1);
	else if (in->ty >= GRID_Y && in->ty < GRID_Y + GRID_H) {
		float cw = (BOT_W - 8.0f) / C, ch = (float)GRID_H / (R > 3 ? R : 3);
		int c = (int)((in->tx - 4) / cw), r = (int)((in->ty - GRID_Y) / ch);
		if (c >= 0 && c < C && r >= 0 && r < R) { s->sr = r; s->sc = c; edit_cell(a); }
	} else if (in->ty >= OPS_Y && in->ty < OPS_Y + OPS_ROWS * 30) {
		int col = (in->tx - 2) * OPS_COLS / (BOT_W - 4), row = (in->ty - OPS_Y) / 30;
		if (col >= 0 && col < OPS_COLS && row >= 0 && row < OPS_ROWS) run_op(a, row * OPS_COLS + col);
	}
}

// ------------------------------------------------------------------ dibujo

static void draw_grid_text(char cells[][MAT_CELL], int rows, int cols, float x, float y, float maxw, float maxh, int sel_r, int sel_c)
{
	float sz = rows > 4 || cols > 4 ? 0.38f : TS_NORMAL;
	float ch = gfx_line_height(sz) + 3;
	if (ch * rows > maxh) ch = maxh / rows;
	float cw[MAT_UI_MAX] = {0}, tot = 0;
	for (int c = 0; c < cols; c++) {
		for (int r = 0; r < rows; r++) {
			float w = gfx_text_width(sz, cells[r * cols + c]) + 14;
			if (w > cw[c]) cw[c] = w;
		}
		tot += cw[c];
	}
	if (tot > maxw) {
		float f = maxw / tot;
		for (int c = 0; c < cols; c++) cw[c] *= f;
		tot = maxw;
	}
	float h = ch * rows;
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
			gfx_text_fit(cx + cw[c] / 2, y + r * ch + 1, sz, COL_TEXT, AL_CENTER, cw[c] - 4, cells[r * cols + c]);
		}
		cx += cw[c];
	}
}

static void draw_eigen(App *a, float y0)
{
	MatState *s = &a->mat;
	char line[200], val[96];
	float y = y0;
	// polinomio característico p(λ) = det(λI - A)
	size_t L = (size_t)snprintf(line, sizeof line, "p(\xCE\xBB) = det(\xCE\xBBI - %c) =", name_of(s->cur));
	bool first = true;
	for (int k = eig.n; k >= 0 && L < sizeof line - 40; k--) {
		if (num_is_zero(&eig.poly[k])) continue;
		fmt_num(&eig.poly[k], &a->cfg.s, true, true, val, sizeof val);
		bool one = k > 0 && !strcmp(val, "1"), mone = k > 0 && !strcmp(val, "-1");
		const char *coef = one ? "" : mone ? "-" : val;
		const char *dot = (one || mone) ? "" : "\xC2\xB7";   // -10/3·λ
		const char *sign = (!first && val[0] != '-') ? "+" : "";
		if (k == 0) L += (size_t)snprintf(line + L, sizeof line - L, " %s%s", sign, val);
		else if (k == 1) L += (size_t)snprintf(line + L, sizeof line - L, " %s%s%s\xCE\xBB", sign, coef, dot);
		else L += (size_t)snprintf(line + L, sizeof line - L, " %s%s%s\xCE\xBB^%d", sign, coef, dot, k);
		first = false;
	}
	gfx_text_fit(10, y, 0.38f, COL_DIM, AL_LEFT, TOP_W - 20, line);
	y += 14;
	for (int i = s->eig_scroll; i < eig.count && y < SCR_H - 26; i++) {
		const EigVal *v = &eig.v[i];
		fmt_root(&v->re, &v->re2, &v->im, v->complex, &a->cfg.s, true, val, sizeof val);
		snprintf(line, sizeof line, "\xCE\xBB%d %s %s", i + 1, v->exact ? "=" : "= aprox.", val);
		gfx_text_fit(10, y, TS_NORMAL, COL_TEXT, AL_LEFT, TOP_W - 150, line);
		char tag[64];
		if (v->mult > 1) snprintf(tag, sizeof tag, "%s, mult. %d", v->exact ? "exacto" : "aprox.", v->mult);
		else snprintf(tag, sizeof tag, "%s", v->exact ? "exacto" : "aproximado");
		gfx_text(TOP_W - 10, y + 2, 0.38f, v->exact ? COL_OK : COL_WARN, AL_RIGHT, tag);
		y += 17;
		if (v->complex) {
			gfx_text(26, y, 0.34f, COL_FAINT, AL_LEFT, "vector propio complejo: no calculado");
			y += 12;
			continue;
		}
		for (int k = 0; k < v->nvec && y < SCR_H - 20; k++) {
			size_t M = (size_t)snprintf(line, sizeof line, "v = [");
			for (int j = 0; j < eig.n && M < sizeof line - 20; j++) {
				fmt_num(&v->vec[k][j], &a->cfg.s, true, true, val, sizeof val);
				M += (size_t)snprintf(line + M, sizeof line - M, "%s%s", j ? ", " : "", val);
			}
			snprintf(line + M, sizeof line - M, "]");
			gfx_text_fit(26, y, 0.40f, COL_ACCENT, AL_LEFT, TOP_W - 140, line);
			char rs[48], rr[24];
			fmt_double(v->residual, 2, rr, sizeof rr);
			snprintf(rs, sizeof rs, "|Av-\xCE\xBBv| = %s", rr);
			gfx_text(TOP_W - 10, y + 1, 0.34f, COL_FAINT, AL_RIGHT, rs);
			y += 13;
		}
	}
	if (eig.count > 1) gfx_text(TOP_W - 10, SCR_H - 13, 0.34f, COL_FAINT, AL_RIGHT, "Circle Pad: desplazar");
}

void mat_draw_top(App *a)
{
	MatState *s = &a->mat;
	draw_status_bar(a, "Matrices");
	if (!disp.valid) refresh(a);
	char t[80];
	snprintf(t, sizeof t, "%c  (%dx%d)%s", name_of(s->cur), disp.rows, disp.cols, disp.symbolic ? "  simb\xC3\xB3lica" : "");
	gfx_text(10, 21, TS_NORMAL, COL_ACCENT, AL_LEFT, t);
	float res_y = 128;
	if (disp.rows) draw_grid_text(disp.cell, disp.rows, disp.cols, 14, 40, TOP_W - 30, 84, s->sr, s->sc);
	else gfx_text_fit(14, 44, TS_SMALL, COL_ERROR, AL_LEFT, TOP_W - 28, disp.err);
	gfx_rect(8, res_y, TOP_W - 16, 1, COL_LINE);
	if (!s->has_res) {
		gfx_text(10, res_y + 8, TS_SMALL, COL_DIM, AL_LEFT, "Elige una operaci\xC3\xB3n abajo. Las celdas admiten expresiones");
		gfx_text(10, res_y + 22, TS_SMALL, COL_DIM, AL_LEFT, "y s\xC3\xADmbolos (a, b, x...). A..F se usan tambi\xC3\xA9n en la calculadora.");
		return;
	}
	gfx_text(10, res_y + 3, TS_SMALL, COL_DIM, AL_LEFT, s->title);
	if (s->res_err) { gfx_text_fit(10, res_y + 20, TS_NORMAL, COL_ERROR, AL_LEFT, TOP_W - 20, s->res_msg); return; }
	gfx_text(TOP_W - 10, res_y + 3, TS_SMALL, s->exact ? COL_OK : COL_WARN, AL_RIGHT, s->exact ? "exacto" : "aproximado");
	if (s->res_kind == 2) draw_eigen(a, res_y + 18);
	else if (s->res_kind == 1) draw_grid_text(s->res_cell, s->rr, s->rc, 14, res_y + 20, TOP_W - 30, SCR_H - res_y - 24, -1, -1);
	else gfx_text_fit(20, res_y + 24, TS_LARGE, COL_TEXT, AL_LEFT, TOP_W - 40, s->res_scalar);
}

void mat_draw_bottom(App *a)
{
	MatState *s = &a->mat;
	draw_tabs(a);
	for (int i = 0; i < MAT_NAMES; i++) {
		char nm[2] = {name_of(i), 0};
		bool cur = s->cur == i;
		draw_button(2 + i * 36, SEL_Y, 34, 24, nm, cur ? KEY_EXE_BG : KEY_CTL_BG, cur ? RGB(0x0B, 0x1A, 0x24) : COL_TEXT, false);
	}
	char t[40];
	snprintf(t, sizeof t, "Y = %c (cambiar)", name_of(s->other));
	draw_button(222, SEL_Y, 96, 24, t, KEY_OP_BG, COL_TEXT, false);
	static char cells[MAT_UI_MAX * MAT_UI_MAX][MAT_CELL];
	int R = 0, C = 0;
	get_cells(a, s->cur, &R, &C, cells);
	gfx_text(8, DIM_Y + 4, 0.38f, COL_DIM, AL_LEFT, "filas");
	draw_button(52, DIM_Y, 30, 22, "-", KEY_CTL_BG, COL_TEXT, false);
	snprintf(t, sizeof t, "%d", R);
	gfx_text(97, DIM_Y + 3, TS_NORMAL, COL_TEXT, AL_CENTER, t);
	draw_button(112, DIM_Y, 30, 22, "+", KEY_CTL_BG, COL_TEXT, false);
	gfx_text(160, DIM_Y + 4, 0.38f, COL_DIM, AL_LEFT, "columnas");
	draw_button(212, DIM_Y, 30, 22, "-", KEY_CTL_BG, COL_TEXT, false);
	snprintf(t, sizeof t, "%d", C);
	gfx_text(257, DIM_Y + 3, TS_NORMAL, COL_TEXT, AL_CENTER, t);
	draw_button(272, DIM_Y, 30, 22, "+", KEY_CTL_BG, COL_TEXT, false);
	if (R && C) {
		float cw = (BOT_W - 8.0f) / C, ch = (float)GRID_H / (R > 3 ? R : 3);
		for (int r = 0; r < R; r++)
			for (int c = 0; c < C; c++) {
				float x = 4 + c * cw, y = GRID_Y + r * ch;
				bool sel = r == s->sr && c == s->sc;
				gfx_rect(x + 1, y + 1, cw - 2, ch - 2, COL_PANEL2);
				if (sel) gfx_frame(x + 1, y + 1, cw - 2, ch - 2, 2, KEY_FOCUS);
				float sz = ch < 18 ? 0.34f : 0.40f;
				gfx_text_fit(x + cw / 2, y + ch / 2 - gfx_line_height(sz) / 2, sz, COL_TEXT, AL_CENTER, cw - 6, cells[r * C + c]);
			}
	}
	float bw = (BOT_W - 4.0f) / OPS_COLS;
	for (int k = 0; k < OPS_ROWS * OPS_COLS; k++) {
		char lab[24];
		op_source(OPS[k].label, name_of(s->cur), name_of(s->other), lab, sizeof lab);
		draw_button(2 + (k % OPS_COLS) * bw, OPS_Y + (k / OPS_COLS) * 30, bw - 2, 28, lab,
		            k < 6 ? KEY_FN_BG : (k == 6 ? KEY_EXE_BG : KEY_OP_BG), k == 6 ? RGB(0x0B, 0x1A, 0x24) : COL_TEXT, false);
	}
	draw_hints("+:celda A:editar B:0 X:det SEL:inv Y:matriz L/R:modo");
}
