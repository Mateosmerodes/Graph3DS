#include "core/value.h"
#include "core/format.h"
#include "parser/ast.h"
#include <string.h>
#include <stdio.h>

size_t mat_bytes(int rows, int cols)
{
	return sizeof(Matrix) + sizeof(Num) * (size_t)rows * (size_t)cols;
}

Matrix *mat_new(Arena *a, int rows, int cols)
{
	if (rows < 1 || cols < 1 || rows > G3_MAT_MAX || cols > G3_MAT_MAX) return NULL;
	Matrix *m = (Matrix *)arena_alloc(a, mat_bytes(rows, cols));
	if (!m) return NULL;
	m->rows = (uint8_t)rows;
	m->cols = (uint8_t)cols;
	for (int i = 0; i < rows * cols; i++) m->e[i] = num_int(0);
	return m;
}

SMatrix *smat_new(Arena *a, int rows, int cols)
{
	if (rows < 1 || cols < 1 || rows > G3_MAT_MAX || cols > G3_MAT_MAX) return NULL;
	size_t sz = sizeof(SMatrix) + sizeof(struct Node *) * (size_t)rows * (size_t)cols;
	SMatrix *m = (SMatrix *)arena_alloc(a, sz);
	if (!m) return NULL;
	memset(m, 0, sz);
	m->rows = (uint8_t)rows;
	m->cols = (uint8_t)cols;
	return m;
}

Matrix *mat_clone(Arena *a, const Matrix *s)
{
	Matrix *m = (Matrix *)arena_alloc(a, mat_bytes(s->rows, s->cols));
	if (m) memcpy(m, s, mat_bytes(s->rows, s->cols));
	return m;
}

bool value_is_exact(const Value *v)
{
	if (v->kind == VAL_NUM) return v->n.kind == NUM_EXACT;
	if (v->kind == VAL_MAT) {
		for (int i = 0; i < v->m->rows * v->m->cols; i++)
			if (v->m->e[i].kind != NUM_EXACT) return false;
		return true;
	}
	if (v->kind == VAL_EXPR || v->kind == VAL_SMAT) return !v->sym_approx;
	return true;
}

void fmt_value(const Value *v, const G3Settings *s, bool pretty, bool prefer_exact, char *buf, size_t n)
{
	if (v->kind == VAL_NUM) {
		if (v->cfmt && s) {
			G3Settings t = *s;
			t.cfmt = v->cfmt == 2 ? CPLX_POLAR : CPLX_RECT;
			if (v->cfmt == 2 && v->n.kind != NUM_COMPLEX) {
				// topolar() de un número real: módulo y argumento (0 o π)
				Num z = num_approx(&v->n);
				z.kind = NUM_COMPLEX;
				z.im = 0;
				fmt_num(&z, &t, pretty, false, buf, n);
			} else fmt_num(&v->n, &t, pretty, prefer_exact, buf, n);
		} else fmt_num(&v->n, s, pretty, prefer_exact, buf, n);
		return;
	}
	if (v->kind == VAL_TEXT) { snprintf(buf, n, "%s", v->text ? v->text : ""); return; }
	if (v->kind == VAL_EXPR) {
		if (!ast_print(v->expr, buf, n) && n > 4) strcpy(buf + n - 4, "...");
		return;
	}
	if (v->kind == VAL_SMAT) {
		size_t L = 0;
		char el[256];
		if (n < 8) { if (n) buf[0] = 0; return; }
		buf[L++] = '[';
		for (int r = 0; r < v->sm->rows; r++)
			for (int c = 0; c < v->sm->cols; c++) {
				if (!ast_print(v->sm->e[r * v->sm->cols + c], el, sizeof el)) strcpy(el, "...");
				const char *sep = c ? "," : (r ? ";" : "");
				if (L + strlen(el) + strlen(sep) + 2 >= n) { strcpy(buf + n - 5, "...]"); return; }
				L += (size_t)sprintf(buf + L, "%s%s", sep, el);
			}
		buf[L++] = ']';
		buf[L] = 0;
		return;
	}
	size_t L = 0;
	char el[64];
	if (n < 4) { if (n) buf[0] = 0; return; }
	buf[L++] = '[';
	for (int r = 0; r < v->m->rows; r++) {
		for (int c = 0; c < v->m->cols; c++) {
			fmt_num(mat_cat(v->m, r, c), s, pretty, prefer_exact, el, sizeof el);
			size_t k = strlen(el);
			const char *sep = c ? "," : (r ? ";" : "");
			if (L + k + strlen(sep) + 2 >= n) { strcpy(buf + (n > 5 ? n - 5 : 0), "...]"); return; }
			L += (size_t)sprintf(buf + L, "%s%s", sep, el);
		}
	}
	buf[L++] = ']';
	buf[L] = 0;
}
