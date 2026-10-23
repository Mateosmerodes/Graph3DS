#include "math/symval.h"
#include "math/poly.h"
#include <stdio.h>
#include <string.h>

#define CHK(x) do { G3Err _e = (x); if (_e) return _e; } while (0)

static G3Err fail(SymEnv *e, G3Err err, const char *m)
{
	snprintf(e->msg, sizeof e->msg, "%s", m);
	return err;
}

static G3Err ctx_err(SymEnv *e, PolyCtx *c)
{
	snprintf(e->msg, sizeof e->msg, "%s", c->msg[0] ? c->msg : g3_err_name(c->err));
	return c->err;
}

// valor -> forma normal
static RatF to_rf(PolyCtx *c, const Value *v)
{
	if (v->kind == VAL_NUM) {
		if (v->n.kind == NUM_COMPLEX) {
			c->err = E_TYPE;
			snprintf(c->msg, sizeof c->msg, "Complejos simb\xC3\xB3licos no admitidos");
			return rf_const(c, num_int(0));
		}
		return rf_const(c, v->n);
	}
	if (v->kind == VAL_EXPR) return rf_from_node(c, v->expr);
	c->err = E_TYPE;
	snprintf(c->msg, sizeof c->msg, "Se esperaba un escalar");
	return rf_const(c, num_int(0));
}

// forma normal -> valor (numérico si es constante)
static G3Err from_rf(SymEnv *e, PolyCtx *c, const RatF *f, Value *out)
{
	if (c->err) return ctx_err(e, c);
	Num k;
	memset(out, 0, sizeof *out);
	if (rf_is_const(f, &k)) { *out = val_num(k); return E_OK; }
	Node *n = rf_to_node(c, f);
	if (!n) return ctx_err(e, c);
	out->kind = VAL_EXPR;
	out->expr = n;
	out->sym_approx = c->approx;
	return E_OK;
}

G3Err sym_from_node(SymEnv *e, const Node *n, Value *out)
{
	PolyCtx c;
	poly_ctx_init(&c, e->a, e->s);
	RatF f = rf_from_node(&c, n);
	return from_rf(e, &c, &f, out);
}

G3Err sym_symbol(SymEnv *e, const char *name, Value *out)
{
	Node *v = ast_var(e->a, name);
	if (!v) return fail(e, E_MEMORY, "Sin memoria");
	memset(out, 0, sizeof *out);
	out->kind = VAL_EXPR;
	out->expr = v;
	return E_OK;
}

// ------------------------------------------------------------------ matrices

typedef struct {
	int r, c;
	RatF e[G3_MAT_MAX * G3_MAT_MAX];
} RMat;

static bool to_rmat(PolyCtx *c, const Value *v, RMat *m)
{
	if (v->kind == VAL_MAT) {
		m->r = v->m->rows; m->c = v->m->cols;
		for (int i = 0; i < m->r * m->c; i++) {
			if (v->m->e[i].kind == NUM_COMPLEX) { c->err = E_TYPE; snprintf(c->msg, sizeof c->msg, "Matrices complejas no admitidas"); return false; }
			m->e[i] = rf_const(c, v->m->e[i]);
		}
		return true;
	}
	if (v->kind == VAL_SMAT) {
		m->r = v->sm->rows; m->c = v->sm->cols;
		for (int i = 0; i < m->r * m->c && !c->err; i++) m->e[i] = rf_from_node(c, v->sm->e[i]);
		return !c->err;
	}
	return false;
}

static G3Err from_rmat(SymEnv *e, PolyCtx *c, const RMat *m, Value *out)
{
	if (c->err) return ctx_err(e, c);
	memset(out, 0, sizeof *out);
	bool all_const = true;
	Num k;
	for (int i = 0; i < m->r * m->c && all_const; i++) all_const = rf_is_const(&m->e[i], &k);
	if (all_const) {
		Matrix *nm = mat_new(e->a, m->r, m->c);
		if (!nm) return fail(e, E_MEMORY, "Sin memoria");
		for (int i = 0; i < m->r * m->c; i++) rf_is_const(&m->e[i], &nm->e[i]);
		*out = val_mat(nm);
		return E_OK;
	}
	SMatrix *sm = smat_new(e->a, m->r, m->c);
	if (!sm) return fail(e, E_MEMORY, "Sin memoria");
	for (int i = 0; i < m->r * m->c; i++) {
		sm->e[i] = rf_to_node(c, &m->e[i]);
		if (!sm->e[i]) return ctx_err(e, c);
	}
	out->kind = VAL_SMAT;
	out->sm = sm;
	out->sym_approx = c->approx;
	return E_OK;
}

static RatF det_rec(PolyCtx *c, const RatF *a, int n)
{
	if (n == 1) return a[0];
	if (n == 2) {
		RatF p = rf_mul(c, &a[0], &a[3]), q = rf_mul(c, &a[1], &a[2]);
		return rf_sub(c, &p, &q);
	}
	RatF acc = rf_const(c, num_int(0));
	RatF minor[(SYM_MAT_MAX - 1) * (SYM_MAT_MAX - 1)];
	for (int j = 0; j < n && !c->err; j++) {
		if (rf_is_zero(&a[j])) continue;   // los ceros no aportan: se omite el menor
		int k = 0;
		for (int r = 1; r < n; r++)
			for (int col = 0; col < n; col++)
				if (col != j) minor[k++] = a[r * n + col];
		RatF d = det_rec(c, minor, n - 1);
		RatF t = rf_mul(c, &a[j], &d);
		acc = (j % 2) ? rf_sub(c, &acc, &t) : rf_add(c, &acc, &t);
	}
	return acc;
}

static void mat_mul_rf(PolyCtx *c, const RMat *x, const RMat *y, RMat *r)
{
	r->r = x->r; r->c = y->c;
	for (int i = 0; i < x->r; i++)
		for (int j = 0; j < y->c && !c->err; j++) {
			RatF acc = rf_const(c, num_int(0));
			for (int k = 0; k < x->c && !c->err; k++) {
				RatF t = rf_mul(c, &x->e[i * x->c + k], &y->e[k * y->c + j]);
				acc = rf_add(c, &acc, &t);
			}
			r->e[i * r->c + j] = acc;
		}
}

static bool inverse_rf(SymEnv *e, PolyCtx *c, const RMat *m, RMat *inv, G3Err *err)
{
	int n = m->r;
	RatF det = det_rec(c, m->e, n);
	if (c->err) { *err = ctx_err(e, c); return false; }
	if (rf_is_zero(&det)) { *err = fail(e, E_SINGULAR, "Matriz singular (determinante 0)"); return false; }
	inv->r = inv->c = n;
	if (n == 1) { RatF one = rf_const(c, num_int(1)); inv->e[0] = rf_div(c, &one, &det); return !c->err; }
	RatF minor[(SYM_MAT_MAX - 1) * (SYM_MAT_MAX - 1)];
	for (int i = 0; i < n; i++)
		for (int j = 0; j < n && !c->err; j++) {
			int k = 0;
			for (int r = 0; r < n; r++)
				for (int col = 0; col < n; col++)
					if (r != i && col != j) minor[k++] = m->e[r * n + col];
			RatF d = det_rec(c, minor, n - 1);
			if ((i + j) % 2) d = rf_neg(c, &d);
			inv->e[j * n + i] = rf_div(c, &d, &det);   // adjunta traspuesta / det
		}
	if (c->err) { *err = ctx_err(e, c); return false; }
	return true;
}

// ------------------------------------------------------------------ operaciones

G3Err sym_neg(SymEnv *e, const Value *a, Value *out)
{
	PolyCtx c;
	poly_ctx_init(&c, e->a, e->s);
	if (a->kind == VAL_SMAT) {
		RMat m;
		if (!to_rmat(&c, a, &m)) return ctx_err(e, &c);
		for (int i = 0; i < m.r * m.c; i++) m.e[i] = rf_neg(&c, &m.e[i]);
		return from_rmat(e, &c, &m, out);
	}
	RatF f = to_rf(&c, a);
	f = rf_neg(&c, &f);
	return from_rf(e, &c, &f, out);
}

G3Err sym_binop(SymEnv *e, int op, const Value *a, const Value *b, Value *out)
{
	PolyCtx c;
	poly_ctx_init(&c, e->a, e->s);
	bool am = a->kind == VAL_MAT || a->kind == VAL_SMAT, bm = b->kind == VAL_MAT || b->kind == VAL_SMAT;
	if (!am && !bm) {
		RatF x = to_rf(&c, a), y = to_rf(&c, b), r;
		if (c.err) return ctx_err(e, &c);
		switch (op) {
		case N_ADD: r = rf_add(&c, &x, &y); break;
		case N_SUB: r = rf_sub(&c, &x, &y); break;
		case N_MUL: r = rf_mul(&c, &x, &y); break;
		case N_DIV: r = rf_div(&c, &x, &y); break;
		case N_POW: {
			Num k;
			int64_t ki;
			if (rf_is_const(&y, &k) && num_is_int(&k, &ki)) { r = rf_powi(&c, &x, ki); break; }
			// exponente simbólico o no entero: se conserva como potencia opaca
			Node *xn = rf_to_node(&c, &x), *yn = rf_to_node(&c, &y);
			if (!xn || !yn) return ctx_err(e, &c);
			Node *p = ast_bin(e->a, N_POW, xn, yn);
			if (!p) return fail(e, E_MEMORY, "Sin memoria");
			r = rf_from_node(&c, p);
			break;
		}
		default: return fail(e, E_TYPE, "Operaci\xC3\xB3n no v\xC3\xA1lida");
		}
		return from_rf(e, &c, &r, out);
	}
	RMat x, y, r;
	if (am && bm) {
		if (!to_rmat(&c, a, &x) || !to_rmat(&c, b, &y)) return ctx_err(e, &c);
		if (op == N_ADD || op == N_SUB) {
			if (x.r != y.r || x.c != y.c) return fail(e, E_DIM, "Dimensiones incompatibles");
			r.r = x.r; r.c = x.c;
			for (int i = 0; i < x.r * x.c; i++) r.e[i] = op == N_ADD ? rf_add(&c, &x.e[i], &y.e[i]) : rf_sub(&c, &x.e[i], &y.e[i]);
			return from_rmat(e, &c, &r, out);
		}
		if (op == N_MUL) {
			if (x.c != y.r) return fail(e, E_DIM, "Dimensiones incompatibles para el producto");
			mat_mul_rf(&c, &x, &y, &r);
			return from_rmat(e, &c, &r, out);
		}
		return fail(e, E_TYPE, "Operaci\xC3\xB3n no v\xC3\xA1lida entre matrices");
	}
	// matriz y escalar
	const Value *mv = am ? a : b, *sv = am ? b : a;
	if (!to_rmat(&c, mv, &x)) return ctx_err(e, &c);
	RatF k = to_rf(&c, sv);
	if (c.err) return ctx_err(e, &c);
	if (op == N_POW && am) {
		Num kn;
		int64_t n;
		if (!rf_is_const(&k, &kn) || !num_is_int(&kn, &n)) return fail(e, E_TYPE, "Exponente de matriz entero requerido");
		if (x.r != x.c) return fail(e, E_DIM, "La matriz debe ser cuadrada");
		if (x.r > SYM_MAT_MAX) return fail(e, E_LIMIT, "Matriz simb\xC3\xB3lica mayor de 6x6");
		if (n > 32 || n < -32) return fail(e, E_LIMIT, "Exponente demasiado alto (m\xC3\xA1x. 32)");
		G3Err err;
		RMat base = x;
		if (n < 0) { if (!inverse_rf(e, &c, &x, &base, &err)) return err; n = -n; }
		r.r = r.c = x.r;
		for (int i = 0; i < x.r * x.r; i++) r.e[i] = rf_const(&c, num_int(i % (x.r + 1) == 0));
		while (n > 0 && !c.err) {
			RMat t;
			if (n & 1) { mat_mul_rf(&c, &r, &base, &t); r = t; }
			n >>= 1;
			if (n) { mat_mul_rf(&c, &base, &base, &t); base = t; }
		}
		return from_rmat(e, &c, &r, out);
	}
	if (op == N_MUL || (op == N_DIV && am)) {
		r = x;
		for (int i = 0; i < x.r * x.c; i++) r.e[i] = op == N_MUL ? rf_mul(&c, &x.e[i], &k) : rf_div(&c, &x.e[i], &k);
		return from_rmat(e, &c, &r, out);
	}
	return fail(e, E_TYPE, "Matriz y escalar: solo *, / y ^");
}

G3Err sym_call(SymEnv *e, BuiltinId id, const char *name, const Value *args, int nargs, Value *out)
{
	Node *call = ast_new(e->a, N_CALL, nargs);
	if (!call) return fail(e, E_MEMORY, "Sin memoria");
	g3_strlcpy(call->name, name, sizeof call->name);
	call->bid = (int16_t)id;
	for (int i = 0; i < nargs; i++) {
		if (args[i].kind == VAL_NUM) call->k[i] = ast_num(e->a, args[i].n);
		else if (args[i].kind == VAL_EXPR) call->k[i] = args[i].expr;
		else return fail(e, E_TYPE, "Funci\xC3\xB3n escalar aplicada a una matriz");
		if (!call->k[i]) return fail(e, E_MEMORY, "Sin memoria");
	}
	return sym_from_node(e, call, out);
}

G3Err sym_matrix(SymEnv *e, int rows, int cols, const Value *cells, Value *out)
{
	PolyCtx c;
	poly_ctx_init(&c, e->a, e->s);
	RMat m;
	m.r = rows; m.c = cols;
	for (int i = 0; i < rows * cols && !c.err; i++) m.e[i] = to_rf(&c, &cells[i]);
	return from_rmat(e, &c, &m, out);
}

G3Err sym_matfunc(SymEnv *e, BuiltinId id, const Value *a, Value *out)
{
	PolyCtx c;
	poly_ctx_init(&c, e->a, e->s);
	RMat m, r;
	if (!to_rmat(&c, a, &m)) return c.err ? ctx_err(e, &c) : fail(e, E_TYPE, "Se esperaba una matriz");
	switch (id) {
	case BI_TRANS:
		r.r = m.c; r.c = m.r;
		for (int i = 0; i < m.r; i++)
			for (int j = 0; j < m.c; j++) r.e[j * m.r + i] = m.e[i * m.c + j];
		return from_rmat(e, &c, &r, out);
	case BI_TRACE: {
		if (m.r != m.c) return fail(e, E_DIM, "La matriz debe ser cuadrada");
		RatF acc = rf_const(&c, num_int(0));
		for (int i = 0; i < m.r; i++) acc = rf_add(&c, &acc, &m.e[i * m.c + i]);
		return from_rf(e, &c, &acc, out);
	}
	case BI_DET: {
		if (m.r != m.c) return fail(e, E_DIM, "La matriz debe ser cuadrada");
		if (m.r > SYM_MAT_MAX) return fail(e, E_LIMIT, "Matriz simb\xC3\xB3lica mayor de 6x6");
		RatF d = det_rec(&c, m.e, m.r);
		return from_rf(e, &c, &d, out);
	}
	case BI_INV: {
		if (m.r != m.c) return fail(e, E_DIM, "La matriz debe ser cuadrada");
		if (m.r > SYM_MAT_MAX) return fail(e, E_LIMIT, "Matriz simb\xC3\xB3lica mayor de 6x6");
		G3Err err;
		if (!inverse_rf(e, &c, &m, &r, &err)) return err;
		return from_rmat(e, &c, &r, out);
	}
	default:
		return fail(e, E_TYPE, "Operaci\xC3\xB3n no admitida con matrices simb\xC3\xB3licas");
	}
}

G3Err sym_charpoly(SymEnv *e, const Value *a, Value *out)
{
	PolyCtx c;
	poly_ctx_init(&c, e->a, e->s);
	// lambda es el primer átomo: el resultado se ordena por potencias de lambda
	RatF lam = rf_atom_name(&c, "lambda");
	RMat m;
	if (!to_rmat(&c, a, &m)) return c.err ? ctx_err(e, &c) : fail(e, E_TYPE, "Se esperaba una matriz");
	if (m.r != m.c) return fail(e, E_DIM, "La matriz debe ser cuadrada");
	if (m.r > SYM_MAT_MAX) return fail(e, E_LIMIT, "M\xC3\xA1ximo 6x6 para el polinomio caracter\xC3\xADstico");
	for (int i = 0; i < m.r; i++) m.e[i * m.c + i] = rf_sub(&c, &m.e[i * m.c + i], &lam);
	RatF d = det_rec(&c, m.e, m.r);
	return from_rf(e, &c, &d, out);
}
