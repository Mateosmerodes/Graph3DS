#include "math/matrix.h"
#include <math.h>
#include <string.h>

#define CHK(e) do { G3Err _e = (e); if (_e) return _e; } while (0)
#define ALLOC(m, r, c) do { (m) = mat_new(a, (r), (c)); if (!(m)) return ((r) > G3_MAT_MAX || (c) > G3_MAT_MAX) ? E_LIMIT : E_MEMORY; } while (0)

static double mag(const Num *x) { return fabs(num_to_double(x)); }

// cero "numérico": exacto si es exacto; con tolerancia relativa si es aproximado
static bool is_zero_tol(const Num *x, double scale)
{
	if (x->kind == NUM_EXACT) return x->p == 0;
	return mag(x) <= 1e-12 * (scale > 1 ? scale : 1);
}

static double max_abs(const Matrix *m)
{
	double s = 0;
	for (int i = 0; i < m->rows * m->cols; i++) { double v = mag(&m->e[i]); if (v > s) s = v; }
	return s;
}

static G3Err check_real(const Matrix *m)
{
	for (int i = 0; i < m->rows * m->cols; i++)
		if (m->e[i].kind == NUM_COMPLEX) return E_TYPE;
	return E_OK;
}

G3Err mat_add(Arena *a, const Matrix *x, const Matrix *y, bool sub, Matrix **out)
{
	if (x->rows != y->rows || x->cols != y->cols) return E_DIM;
	Matrix *r;
	ALLOC(r, x->rows, x->cols);
	for (int i = 0; i < x->rows * x->cols; i++)
		CHK(sub ? num_sub(&x->e[i], &y->e[i], &r->e[i]) : num_add(&x->e[i], &y->e[i], &r->e[i]));
	*out = r;
	return E_OK;
}

G3Err mat_mul(Arena *a, const Matrix *x, const Matrix *y, Matrix **out)
{
	if (x->cols != y->rows) return E_DIM;
	Matrix *r;
	ALLOC(r, x->rows, y->cols);
	for (int i = 0; i < x->rows; i++)
		for (int j = 0; j < y->cols; j++) {
			Num acc = num_int(0), t;
			for (int k = 0; k < x->cols; k++) {
				CHK(num_mul(mat_cat(x, i, k), mat_cat(y, k, j), &t));
				CHK(num_add(&acc, &t, &acc));
			}
			*mat_at(r, i, j) = acc;
		}
	*out = r;
	return E_OK;
}

G3Err mat_scale(Arena *a, const Matrix *x, const Num *k, bool divide, Matrix **out)
{
	if (divide && num_is_zero(k)) return E_DIV0;
	Matrix *r;
	ALLOC(r, x->rows, x->cols);
	for (int i = 0; i < x->rows * x->cols; i++)
		CHK(divide ? num_div(&x->e[i], k, &r->e[i]) : num_mul(&x->e[i], k, &r->e[i]));
	*out = r;
	return E_OK;
}

G3Err mat_neg(Arena *a, const Matrix *x, Matrix **out)
{
	Num m1 = num_int(-1);
	return mat_scale(a, x, &m1, false, out);
}

G3Err mat_transpose(Arena *a, const Matrix *x, Matrix **out)
{
	Matrix *r;
	ALLOC(r, x->cols, x->rows);
	for (int i = 0; i < x->rows; i++)
		for (int j = 0; j < x->cols; j++)
			*mat_at(r, j, i) = *mat_cat(x, i, j);
	*out = r;
	return E_OK;
}

G3Err mat_identity(Arena *a, int n, Matrix **out)
{
	if (n < 1 || n > G3_MAT_MAX) return n < 1 ? E_DOMAIN : E_LIMIT;
	Matrix *r;
	ALLOC(r, n, n);
	for (int i = 0; i < n; i++) *mat_at(r, i, i) = num_int(1);
	*out = r;
	return E_OK;
}

static void swap_rows(Matrix *m, int r1, int r2)
{
	if (r1 == r2) return;
	for (int c = 0; c < m->cols; c++) {
		Num t = *mat_at(m, r1, c);
		*mat_at(m, r1, c) = *mat_at(m, r2, c);
		*mat_at(m, r2, c) = t;
	}
}

// elige pivote en la columna c desde la fila r: el de mayor magnitud no nulo
static int pick_pivot(const Matrix *m, int r, int c, double scale)
{
	int best = -1;
	double bv = -1;
	for (int i = r; i < m->rows; i++) {
		const Num *v = mat_cat(m, i, c);
		if (is_zero_tol(v, scale)) continue;
		double mv = mag(v);
		if (mv > bv) { bv = mv; best = i; }
	}
	return best;
}

// fila[t] -= f * fila[s]  (desde la columna c0)
static G3Err row_sub(Matrix *m, int t, int s, const Num *f, int c0)
{
	for (int c = c0; c < m->cols; c++) {
		Num p;
		CHK(num_mul(f, mat_at(m, s, c), &p));
		CHK(num_sub(mat_at(m, t, c), &p, mat_at(m, t, c)));
	}
	return E_OK;
}

G3Err mat_det(Arena *a, const Matrix *x, Num *out)
{
	if (x->rows != x->cols) return E_DIM;
	CHK(check_real(x));
	size_t mk = arena_mark(a);
	Matrix *m = mat_clone(a, x);
	if (!m) return E_MEMORY;
	double scale = max_abs(m);
	int n = m->rows;
	Num det = num_int(1);
	for (int c = 0; c < n; c++) {
		int p = pick_pivot(m, c, c, scale);
		if (p < 0) {
			// columna sin pivote: determinante nulo (exacto solo si todo es exacto)
			Value vm = val_mat(m);
			*out = value_is_exact(&vm) ? num_int(0) : num_real(0);
			arena_release(a, mk);
			return E_OK;
		}
		if (p != c) { swap_rows(m, p, c); CHK(num_neg(&det, &det)); }
		const Num *piv = mat_at(m, c, c);
		CHK(num_mul(&det, piv, &det));
		for (int r = c + 1; r < n; r++) {
			if (is_zero_tol(mat_at(m, r, c), scale)) continue;
			Num f;
			CHK(num_div(mat_at(m, r, c), piv, &f));
			CHK(row_sub(m, r, c, &f, c));
		}
	}
	*out = det;
	arena_release(a, mk);
	return E_OK;
}

// Gauss-Jordan sobre la matriz aumentada m (n filas). Devuelve rango.
static G3Err gauss_jordan(Matrix *m, int ncols_elim, int *rank)
{
	double scale = max_abs(m);
	int r = 0;
	for (int c = 0; c < ncols_elim && r < m->rows; c++) {
		int p = pick_pivot(m, r, c, scale);
		if (p < 0) { for (int i = r; i < m->rows; i++) *mat_at(m, i, c) = num_is_exact(mat_at(m, i, c)) ? num_int(0) : num_real(0); continue; }
		swap_rows(m, p, r);
		Num piv = *mat_at(m, r, c);
		for (int k = c; k < m->cols; k++) CHK(num_div(mat_at(m, r, k), &piv, mat_at(m, r, k)));
		for (int i = 0; i < m->rows; i++) {
			if (i == r) continue;
			Num f = *mat_at(m, i, c);
			if (is_zero_tol(&f, scale)) { if (!num_is_exact(&f)) *mat_at(m, i, c) = num_real(0); continue; }
			CHK(row_sub(m, i, r, &f, c));
			if (!num_is_exact(mat_at(m, i, c))) *mat_at(m, i, c) = num_real(0);
		}
		r++;
	}
	*rank = r;
	return E_OK;
}

G3Err mat_inverse(Arena *a, const Matrix *x, Matrix **out)
{
	if (x->rows != x->cols) return E_DIM;
	CHK(check_real(x));
	int n = x->rows;
	// la matriz aumentada [A|I] puede superar G3_MAT_MAX columnas: se reserva a mano
	Matrix *m = (Matrix *)arena_alloc(a, mat_bytes(n, 2 * n));
	if (!m) return E_MEMORY;
	m->rows = (uint8_t)n;
	m->cols = (uint8_t)(2 * n);
	for (int i = 0; i < n; i++)
		for (int j = 0; j < 2 * n; j++)
			*mat_at(m, i, j) = j < n ? *mat_cat(x, i, j) : num_int(j - n == i);
	int rank;
	CHK(gauss_jordan(m, n, &rank));
	if (rank < n) return E_SINGULAR;
	Matrix *r;
	ALLOC(r, n, n);
	for (int i = 0; i < n; i++)
		for (int j = 0; j < n; j++) *mat_at(r, i, j) = *mat_at(m, i, n + j);
	*out = r;
	return E_OK;
}

G3Err mat_powi(Arena *a, const Matrix *x, int64_t n, Matrix **out)
{
	if (x->rows != x->cols) return E_DIM;
	if (n > 1024 || n < -1024) return E_LIMIT;
	Matrix *base = (Matrix *)x, *r;
	if (n < 0) { CHK(mat_inverse(a, x, &base)); n = -n; }
	CHK(mat_identity(a, x->rows, &r));
	while (n > 0) {
		if (n & 1) CHK(mat_mul(a, r, base, &r));
		n >>= 1;
		if (n) CHK(mat_mul(a, base, base, &base));
	}
	*out = r;
	return E_OK;
}

G3Err mat_solve(Arena *a, const Matrix *A, const Matrix *b, Matrix **out)
{
	if (A->rows != A->cols) return E_DIM;
	int n = A->rows;
	if (vec_len(b) != n) return E_DIM;
	CHK(check_real(A));
	CHK(check_real(b));
	Matrix *m = (Matrix *)arena_alloc(a, mat_bytes(n, n + 1));
	if (!m) return E_MEMORY;
	m->rows = (uint8_t)n;
	m->cols = (uint8_t)(n + 1);
	for (int i = 0; i < n; i++) {
		for (int j = 0; j < n; j++) *mat_at(m, i, j) = *mat_cat(A, i, j);
		*mat_at(m, i, n) = b->e[i];
	}
	int rank;
	CHK(gauss_jordan(m, n, &rank));
	if (rank < n) return E_SINGULAR;
	Matrix *r;
	ALLOC(r, n, 1);
	for (int i = 0; i < n; i++) *mat_at(r, i, 0) = *mat_at(m, i, n);
	*out = r;
	return E_OK;
}

G3Err mat_rref(Arena *a, const Matrix *x, Matrix **out, int *rank)
{
	CHK(check_real(x));
	Matrix *m = mat_clone(a, x);
	if (!m) return E_MEMORY;
	int rk;
	CHK(gauss_jordan(m, m->cols, &rk));
	if (out) *out = m;
	if (rank) *rank = rk;
	return E_OK;
}

G3Err mat_trace(const Matrix *x, Num *out)
{
	if (x->rows != x->cols) return E_DIM;
	Num s = num_int(0);
	for (int i = 0; i < x->rows; i++) CHK(num_add(&s, mat_cat(x, i, i), &s));
	*out = s;
	return E_OK;
}

int vec_len(const Matrix *v)
{
	if (v->rows == 1) return v->cols;
	if (v->cols == 1) return v->rows;
	return -1;
}

G3Err vec_dot(const Matrix *u, const Matrix *v, Num *out)
{
	int n = vec_len(u);
	if (n < 0 || n != vec_len(v)) return E_DIM;
	Num s = num_int(0), t;
	for (int i = 0; i < n; i++) {
		CHK(num_mul(&u->e[i], &v->e[i], &t));
		CHK(num_add(&s, &t, &s));
	}
	*out = s;
	return E_OK;
}

G3Err vec_cross(Arena *a, const Matrix *u, const Matrix *v, Matrix **out)
{
	if (vec_len(u) != 3 || vec_len(v) != 3) return E_DIM;
	Matrix *r;
	ALLOC(r, u->rows, u->cols);
	static const int idx[3][2] = {{1, 2}, {2, 0}, {0, 1}};
	for (int i = 0; i < 3; i++) {
		Num p1, p2;
		CHK(num_mul(&u->e[idx[i][0]], &v->e[idx[i][1]], &p1));
		CHK(num_mul(&u->e[idx[i][1]], &v->e[idx[i][0]], &p2));
		CHK(num_sub(&p1, &p2, &r->e[i]));
	}
	*out = r;
	return E_OK;
}

G3Err vec_norm(const Matrix *v, const G3Settings *s, Num *out)
{
	Num acc = num_int(0), t;
	for (int i = 0; i < v->rows * v->cols; i++) {
		const Num *x = &v->e[i];
		if (x->kind == NUM_COMPLEX) {
			Num m;
			CHK(num_func1(BI_ABS, x, s, &m));
			CHK(num_mul(&m, &m, &t));
		} else CHK(num_mul(x, x, &t));
		CHK(num_add(&acc, &t, &acc));
	}
	return num_func1(BI_SQRT, &acc, s, out);
}
