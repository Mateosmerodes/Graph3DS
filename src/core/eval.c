#include "core/eval.h"
#include "core/format.h"
#include "math/matrix.h"
#include "math/symdiff.h"
#include "math/rational.h"
#include "math/symval.h"
#include "math/eigen.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static const Value VNONE = {0};

void eval_init(EvalCtx *c, const G3Settings *s, SymTable *st, Arena *arena)
{
	memset(c, 0, sizeof *c);
	c->set = s;
	c->st = st;
	c->arena = arena;
	c->max_steps = G3_MAX_STEPS;
	c->symbolic = s->symbolic;
}

void eval_fail(EvalCtx *c, G3Err e, const char *fmt, ...)
{
	if (c->err) return;
	c->err = e;
	if (fmt) {
		va_list ap;
		va_start(ap, fmt);
		vsnprintf(c->msg, sizeof c->msg, fmt, ap);
		va_end(ap);
	} else {
		g3_strlcpy(c->msg, g3_err_name(e), sizeof c->msg);
	}
}

static Value fail_v(EvalCtx *c, G3Err e, const char *msg)
{
	eval_fail(c, e, "%s", msg ? msg : g3_err_name(e));
	return VNONE;
}

// Reciben punteros: el resultado se lee DESPUÉS de que la llamada que lo
// produce haya terminado (el orden de evaluación de argumentos no está definido).
static Value chk(EvalCtx *c, G3Err e, const Num *n)
{
	if (e) return fail_v(c, e, NULL);
	return val_num(*n);
}

static Value chk_m(EvalCtx *c, G3Err e, Matrix *const *m)
{
	if (e) return fail_v(c, e, NULL);
	return val_mat(*m);
}

// ---------------------------------------------------------------- locales

static bool push_local(EvalCtx *c, const char *name, Value v)
{
	if (c->nloc >= G3_MAX_LOCALS) { eval_fail(c, E_LIMIT, "Demasiadas variables locales"); return false; }
	c->loc[c->nloc].name = name;
	c->loc[c->nloc].v = v;
	c->nloc++;
	return true;
}

static const Value *find_local(const EvalCtx *c, const char *name)
{
	for (int i = c->nloc - 1; i >= c->loc_base; i--)
		if (!strcmp(c->loc[i].name, name)) return &c->loc[i].v;
	return NULL;
}

// ---------------------------------------------------------------- operaciones

// resultado de una operación simbólica
static Value sym_res(EvalCtx *c, G3Err e, SymEnv *env, const Value *v)
{
	if (e) return fail_v(c, e, env->msg[0] ? env->msg : NULL);
	return *v;
}

static Value binop(EvalCtx *c, NodeType op, Value a, Value b)
{
	if (a.kind == VAL_TEXT || b.kind == VAL_TEXT) return fail_v(c, E_TYPE, "Resultado de texto no operable");
	Num r;
	Matrix *m;
	if (val_is_sym(&a) || val_is_sym(&b)) {
		SymEnv env = {c->arena, c->set, ""};
		Value out;
		G3Err e = sym_binop(&env, op, &a, &b, &out);
		return sym_res(c, e, &env, &out);
	}
	if (a.kind == VAL_NUM && b.kind == VAL_NUM) {
		Value res;
		switch (op) {
		case N_ADD: res = chk(c, num_add(&a.n, &b.n, &r), &r); break;
		case N_SUB: res = chk(c, num_sub(&a.n, &b.n, &r), &r); break;
		case N_MUL: res = chk(c, num_mul(&a.n, &b.n, &r), &r); break;
		case N_DIV: res = chk(c, num_div(&a.n, &b.n, &r), &r); break;
		case N_POW: res = chk(c, num_pow(&a.n, &b.n, c->set, &r), &r); break;
		default: return fail_v(c, E_TYPE, NULL);
		}
		// formato contextual: un operando en forma polar da un resultado polar
		if (a.cfmt == 2 || b.cfmt == 2) res.cfmt = 2;
		return res;
	}
	if (a.kind == VAL_MAT && b.kind == VAL_MAT) {
		switch (op) {
		case N_ADD: return chk_m(c, mat_add(c->arena, a.m, b.m, false, &m), &m);
		case N_SUB: return chk_m(c, mat_add(c->arena, a.m, b.m, true, &m), &m);
		case N_MUL: return chk_m(c, mat_mul(c->arena, a.m, b.m, &m), &m);
		default: return fail_v(c, E_TYPE, "Operacion no valida entre matrices");
		}
	}
	if (a.kind == VAL_MAT && b.kind == VAL_NUM) {
		int64_t n;
		switch (op) {
		case N_MUL: return chk_m(c, mat_scale(c->arena, a.m, &b.n, false, &m), &m);
		case N_DIV: return chk_m(c, mat_scale(c->arena, a.m, &b.n, true, &m), &m);
		case N_POW:
			if (!num_is_int(&b.n, &n)) return fail_v(c, E_TYPE, "Exponente de matriz no entero");
			return chk_m(c, mat_powi(c->arena, a.m, n, &m), &m);
		default: return fail_v(c, E_TYPE, "Matriz y escalar: solo * / ^");
		}
	}
	// escalar (op) matriz
	if (op == N_MUL) return chk_m(c, mat_scale(c->arena, b.m, &a.n, false, &m), &m);
	return fail_v(c, E_TYPE, "Escalar y matriz: solo *");
}

static bool want_num(EvalCtx *c, const Value *v)
{
	if (v->kind != VAL_NUM) { eval_fail(c, E_TYPE, "Se esperaba un escalar"); return false; }
	return true;
}

static bool want_real(EvalCtx *c, const Value *v, double *out)
{
	if (!want_num(c, v)) return false;
	if (v->n.kind == NUM_COMPLEX) { eval_fail(c, E_TYPE, "Se esperaba un numero real"); return false; }
	*out = num_to_double(&v->n);
	if (!isfinite(*out)) { eval_fail(c, E_NONFINITE, NULL); return false; }
	return true;
}

static bool want_mat(EvalCtx *c, const Value *v)
{
	if (v->kind != VAL_MAT) { eval_fail(c, E_TYPE, "Se esperaba una matriz o vector"); return false; }
	return true;
}

// ---------------------------------------------------------------- formas especiales

double eval_real_closure(void *ud, double x, G3Err *err)
{
	RealClosure *rc = (RealClosure *)ud;
	EvalCtx *c = rc->c;
	if (c->err) { *err = c->err; return NAN; }
	size_t mk = arena_mark(c->arena);
	if (!push_local(c, rc->var, val_num(num_real(x)))) { *err = c->err; return NAN; }
	Value v = eval_node(c, rc->expr);
	c->nloc--;
	arena_release(c->arena, mk);
	if (c->err) {
		// los errores de dominio/división son "f no definida aquí" (NaN), no abortan
		G3Err e = c->err;
		if (e == E_DOMAIN || e == E_DIV0 || e == E_OVERFLOW || e == E_NONFINITE) {
			c->err = E_OK;
			c->msg[0] = 0;
			return NAN;
		}
		*err = e;
		return NAN;
	}
	if (v.kind != VAL_NUM) { eval_fail(c, E_TYPE, "La expresion debe ser escalar"); *err = E_TYPE; return NAN; }
	if (v.n.kind == NUM_COMPLEX) return NAN;
	return num_to_double(&v.n);
}

static const char *var_arg(EvalCtx *c, const Node *n)
{
	if (n->type != N_VAR || n->bid >= 0 || name_reserved(n->name)) {
		eval_fail(c, E_ARGS, "El 2o argumento debe ser una variable");
		return NULL;
	}
	return n->name;
}

static Value numeric_result(EvalCtx *c, G3Err e, NumResult *r)
{
	c->last_num = *r;
	c->used_numeric = true;
	if (e) {
		eval_fail(c, e, "%s: %s", g3_err_name(e), r->why ? r->why : r->method);
		return VNONE;
	}
	return val_num(num_real(r->value));
}

Node *eval_inline_user(EvalCtx *c, const Node *n, int depth)
{
	if (!n || c->err) return NULL;
	if (depth > 16) { eval_fail(c, E_RECURSION, "Anidamiento de funciones excesivo"); return NULL; }
	if (n->type == N_VAR && n->bid < 0 && !find_local(c, n->name)) {
		const UFunc *f = symtab_get_func(c->st, n->name);
		if (f && f->np == 0) return eval_inline_user(c, f->body, depth + 1);   // A := expr
	}
	if (n->type == N_CALL && n->bid == BI_NONE) {
		const UFunc *f = symtab_get_func(c->st, n->name);
		if (f) {
			if (f->np != n->nk) { eval_fail(c, E_ARGS, "%s espera %d argumentos", f->name, f->np); return NULL; }
			Node *args[G3_MAX_PARAMS];
			for (int i = 0; i < n->nk; i++) {
				args[i] = eval_inline_user(c, n->k[i], depth);
				if (!args[i]) return NULL;
			}
			Node *body = ast_subst(c->arena, f->body, f->np, (const char (*)[G3_NAME_MAX])f->params, args);
			if (!body) { eval_fail(c, E_MEMORY, NULL); return NULL; }
			return eval_inline_user(c, body, depth + 1);
		}
	}
	Node *m = ast_new(c->arena, (NodeType)n->type, n->nk);
	if (!m) { eval_fail(c, E_MEMORY, NULL); return NULL; }
	Node **kids = m->k;
	*m = *n;
	m->k = kids;
	for (int i = 0; i < n->nk; i++) {
		m->k[i] = eval_inline_user(c, n->k[i], depth);
		if (!m->k[i]) return NULL;
	}
	return m;
}

// ---------------------------------------------------------------- cálculo vectorial

// AST de un valor escalar (numérico o simbólico)
static Node *value_node(EvalCtx *c, const Value *v)
{
	if (v->kind == VAL_EXPR) return v->expr;
	if (v->kind == VAL_NUM) return ast_num(c->arena, v->n);
	return NULL;
}

// componentes de un vector (VAL_MAT o VAL_SMAT 1xn / nx1) como AST
static int vector_nodes(EvalCtx *c, const Value *v, Node **out, int max)
{
	int n;
	if (v->kind == VAL_MAT) {
		n = vec_len(v->m);
		if (n < 0 || n > max) return -1;
		for (int i = 0; i < n; i++) out[i] = ast_num(c->arena, v->m->e[i]);
		return n;
	}
	if (v->kind == VAL_SMAT) {
		int r = v->sm->rows, k = v->sm->cols;
		if (r != 1 && k != 1) return -1;
		n = r * k;
		if (n > max) return -1;
		for (int i = 0; i < n; i++) out[i] = v->sm->e[i];
		return n;
	}
	return -1;
}

typedef struct { EvalCtx *c; const Node *expr; int nv; const char *const *names; double *pt; int var; } MultiClosure;

static double multi_closure(void *ud, double x, G3Err *err)
{
	MultiClosure *m = (MultiClosure *)ud;
	EvalCtx *c = m->c;
	size_t mk = arena_mark(c->arena);
	int saved = c->nloc;
	for (int i = 0; i < m->nv; i++)
		if (!push_local(c, m->names[i], val_num(num_real(i == m->var ? x : m->pt[i])))) { *err = c->err; return NAN; }
	Value v = eval_node(c, m->expr);
	c->nloc = saved;
	arena_release(c->arena, mk);
	if (c->err) {
		G3Err e = c->err;
		if (e == E_DOMAIN || e == E_DIV0 || e == E_OVERFLOW || e == E_NONFINITE) { c->err = E_OK; c->msg[0] = 0; return NAN; }
		*err = e;
		return NAN;
	}
	if (v.kind != VAL_NUM || v.n.kind == NUM_COMPLEX) return NAN;
	return num_to_double(&v.n);
}

// derivada parcial de 'f' respecto a names[k]: simbólica (normalizada) o, si no
// existe y hay punto, numérica (Ridders). Devuelve el valor (simbólico o numérico).
static bool partial(EvalCtx *c, Node *f, int k, int nv, const char *const *names, double *pt, bool have_pt, Value *out)
{
	G3Err e = E_OK;
	char msg[64] = "";
	Node *d = sym_diff(c->arena, f, names[k], c->set, &e, msg, sizeof msg);
	if (d) {
		SymEnv env = {c->arena, c->set, ""};
		if ((e = sym_from_node(&env, d, out))) { eval_fail(c, e, "%s", env.msg); return false; }
		if (!have_pt) return true;
		// se evalúa en el punto
		Node *dn = value_node(c, out);
		if (!dn) { eval_fail(c, E_TYPE, NULL); return false; }
		int saved = c->nloc;
		for (int i = 0; i < nv; i++)
			if (!push_local(c, names[i], val_num(num_real(pt[i])))) return false;
		Value v = eval_node(c, dn);
		c->nloc = saved;
		if (c->err) return false;
		*out = v;
		return true;
	}
	if (!have_pt) {
		eval_fail(c, E_TYPE, "Derivada simbolica no disponible (%s): indica un punto", msg[0] ? msg : "funcion");
		return false;
	}
	MultiClosure mc = {c, f, nv, names, pt, k};
	NumResult r;
	e = nd_derivative(multi_closure, &mc, pt[k], &r);
	if (c->err) return false;
	c->last_num = r;
	c->used_numeric = true;
	if (e) { eval_fail(c, e, "%s: %s", g3_err_name(e), r.why ? r.why : r.method); return false; }
	*out = val_num(num_real(r.value));
	return true;
}

static Value vector_calculus(EvalCtx *c, const Node *n)
{
	BuiltinId id = (BuiltinId)n->bid;
	const char *names[6];
	int nv = 0;
	const Node *vn = n->k[1];
	if (vn->type == N_VAR && vn->bid < 0 && !name_reserved(vn->name)) names[nv++] = vn->name;
	else if (vn->type == N_MAT && (vn->rows == 1 || vn->cols == 1) && vn->nk <= 6) {
		for (int i = 0; i < vn->nk; i++) {
			const Node *v = vn->k[i];
			if (v->type != N_VAR || v->bid >= 0 || name_reserved(v->name)) return fail_v(c, E_ARGS, "Las variables deben ser nombres: [x,y,z]");
			for (int j = 0; j < nv; j++) if (!strcmp(names[j], v->name)) return fail_v(c, E_ARGS, "Variable repetida");
			names[nv++] = v->name;
		}
	} else return fail_v(c, E_ARGS, "2o argumento: lista de variables [x,y,z]");
	// punto opcional (se evalúa antes de ligar las variables)
	double pt[6] = {0};
	bool have_pt = n->nk >= 3;
	if (have_pt) {
		Value p = eval_node(c, n->k[2]);
		if (c->err) return VNONE;
		if (p.kind == VAL_NUM && nv == 1 && p.n.kind != NUM_COMPLEX) pt[0] = num_to_double(&p.n);
		else if (p.kind == VAL_MAT && vec_len(p.m) == nv) for (int i = 0; i < nv; i++) pt[i] = num_to_double(&p.m->e[i]);
		else return fail_v(c, E_DIM, "El punto debe tener tantas coordenadas como variables");
	}
	// F con las variables de coordenadas como símbolos (aunque tengan valor global)
	int saved = c->nloc;
	bool saved_sym = c->symbolic;
	for (int i = 0; i < nv; i++) {
		Value s;
		SymEnv env = {c->arena, c->set, ""};
		if (sym_symbol(&env, names[i], &s) || !push_local(c, names[i], s)) { c->nloc = saved; return fail_v(c, E_MEMORY, NULL); }
	}
	c->symbolic = true;
	Value F = eval_node(c, n->k[0]);
	c->symbolic = saved_sym;
	c->nloc = saved;
	if (c->err) return VNONE;
	Value comp[6];
	if (id == BI_GRAD) {
		Node *f = value_node(c, &F);
		if (!f) return fail_v(c, E_TYPE, "grad requiere una funcion escalar");
		for (int k = 0; k < nv; k++)
			if (!partial(c, f, k, nv, names, pt, have_pt, &comp[k])) return VNONE;
		SymEnv env = {c->arena, c->set, ""};
		Value out;
		G3Err e = sym_matrix(&env, 1, nv, comp, &out);
		return sym_res(c, e, &env, &out);
	}
	Node *Fc[6];
	int nf = vector_nodes(c, &F, Fc, 6);
	if (nf < 0) return fail_v(c, E_TYPE, id == BI_DIV ? "div requiere un campo vectorial" : "rot requiere un campo vectorial");
	if (id == BI_DIV) {
		if (nf != nv) return fail_v(c, E_DIM, "div: el campo y las variables deben tener la misma dimension");
		Value acc = val_num(num_int(0));
		for (int k = 0; k < nv; k++) {
			Value d;
			if (!partial(c, Fc[k], k, nv, names, pt, have_pt, &d)) return VNONE;
			acc = binop(c, N_ADD, acc, d);
			if (c->err) return VNONE;
		}
		return acc;
	}
	// rot: solo campos de 3 componentes en 3 variables
	if (nf != 3 || nv != 3) return fail_v(c, E_DIM, "rot requiere un campo 3D en 3 variables");
	static const int idx[3][4] = {{2, 1, 1, 2}, {0, 2, 2, 0}, {1, 0, 0, 1}};  // (dR/dy - dQ/dz), ...
	for (int i = 0; i < 3; i++) {
		Value d1, d2;
		if (!partial(c, Fc[idx[i][0]], idx[i][1], nv, names, pt, have_pt, &d1)) return VNONE;
		if (!partial(c, Fc[idx[i][2]], idx[i][3], nv, names, pt, have_pt, &d2)) return VNONE;
		comp[i] = binop(c, N_SUB, d1, d2);
		if (c->err) return VNONE;
	}
	SymEnv env = {c->arena, c->set, ""};
	Value out;
	G3Err e = sym_matrix(&env, 1, 3, comp, &out);
	return sym_res(c, e, &env, &out);
}

static Value special_form(EvalCtx *c, const Node *n)
{
	BuiltinId id = (BuiltinId)n->bid;
	if (id == BI_GRAD || id == BI_DIV || id == BI_ROT) return vector_calculus(c, n);
	const char *var = var_arg(c, n->k[1]);
	if (!var) return VNONE;
	const Node *expr = n->k[0];
	RealClosure rc = {c, expr, var};
	NumResult r;
	double a, b;

	switch (id) {
	case BI_DERIV: {
		Value x0 = eval_node(c, n->k[2]);
		if (c->err || !want_real(c, &x0, &a)) return VNONE;
		G3Err e = nd_derivative(eval_real_closure, &rc, a, &r);
		if (c->err) return VNONE;
		Value nv = numeric_result(c, e, &r);
		if (c->err) return VNONE;
		// si existe derivada simbólica y su valor exacto coincide, se da el exacto
		if (x0.n.kind == NUM_EXACT) {
			bool prev_numeric = c->used_numeric;
			size_t mk = arena_mark(c->arena);
			G3Err se = E_OK;
			char sm[8];
			Node *inl = eval_inline_user(c, expr, 0);
			Node *d = (inl && !c->err) ? sym_diff(c->arena, inl, var, c->set, &se, sm, sizeof sm) : NULL;
			c->err = E_OK;
			if (d) {
				if (push_local(c, var, x0)) {
					Value ex = eval_node(c, d);
					c->nloc--;
					if (!c->err && ex.kind == VAL_NUM && ex.n.kind == NUM_EXACT &&
					    fabs(num_to_double(&ex.n) - r.value) <= 1e-6 * fmax(1.0, fabs(r.value))) {
						c->used_numeric = prev_numeric;
						return ex;
					}
				}
				c->err = E_OK;
				c->msg[0] = 0;
			}
			arena_release(c->arena, mk);
		}
		return nv;
	}
	case BI_INTEG: {
		Value va = eval_node(c, n->k[2]);
		if (c->err || !want_real(c, &va, &a)) return VNONE;
		Value vb = eval_node(c, n->k[3]);
		if (c->err || !want_real(c, &vb, &b)) return VNONE;
		G3Err e = nd_integrate(eval_real_closure, &rc, a, b, fmax(c->set->tol, 1e-12), 200, &r);
		if (c->err) return VNONE;
		return numeric_result(c, e, &r);
	}
	case BI_SOLVE: {
		Value x0 = eval_node(c, n->k[2]);
		if (c->err || !want_real(c, &x0, &a)) return VNONE;
		G3Err e = nd_newton(eval_real_closure, &rc, a, c->set->tol, c->set->max_iter, &r);
		if (c->err) return VNONE;
		return numeric_result(c, e, &r);
	}
	case BI_BISECT: {
		Value va = eval_node(c, n->k[2]);
		if (c->err || !want_real(c, &va, &a)) return VNONE;
		Value vb = eval_node(c, n->k[3]);
		if (c->err || !want_real(c, &vb, &b)) return VNONE;
		G3Err e = nd_bisect(eval_real_closure, &rc, a, b, c->set->tol, c->set->max_iter * 2, &r);
		if (c->err) return VNONE;
		return numeric_result(c, e, &r);
	}
	case BI_SUM:
	case BI_PROD: {
		Value va = eval_node(c, n->k[2]);
		if (c->err) return VNONE;
		Value vb = eval_node(c, n->k[3]);
		if (c->err) return VNONE;
		int64_t i0, i1;
		if (va.kind != VAL_NUM || vb.kind != VAL_NUM || !num_is_int(&va.n, &i0) || !num_is_int(&vb.n, &i1))
			return fail_v(c, E_ARGS, "Limites enteros requeridos");
		if (i1 - i0 > 100000) return fail_v(c, E_LIMIT, "Mas de 100000 terminos");
		Value acc = val_num(num_int(id == BI_SUM ? 0 : 1));
		for (int64_t k = i0; k <= i1; k++) {
			size_t mk = arena_mark(c->arena);
			if (!push_local(c, var, val_num(num_int(k)))) return VNONE;
			Value t = eval_node(c, expr);
			c->nloc--;
			if (c->err) return VNONE;
			Value nacc = binop(c, id == BI_SUM ? N_ADD : N_MUL, acc, t);
			if (c->err) return VNONE;
			if (nacc.kind == VAL_NUM) {
				arena_release(c->arena, mk);   // escalar: se puede liberar la memoria temporal
			}
			acc = nacc;
		}
		return acc;
	}
	case BI_DIFF: {
		Node *inl = eval_inline_user(c, expr, 0);
		if (!inl) return VNONE;
		G3Err e = E_OK;
		char msg[64] = "";
		Node *d = sym_diff(c->arena, inl, var, c->set, &e, msg, sizeof msg);
		if (!d) return fail_v(c, e ? e : E_TYPE, msg[0] ? msg : "Derivada simbolica no disponible");
		// resultado simbólico en forma normal (operable: se puede seguir derivando o sumando)
		SymEnv env = {c->arena, c->set, ""};
		Value out;
		e = sym_from_node(&env, d, &out);
		return sym_res(c, e, &env, &out);
	}
	default:
		return fail_v(c, E_TYPE, NULL);
	}
}

// ---------------------------------------------------------------- funciones predefinidas

// ---------------------------------------------------------------- vectores (numéricos y simbólicos)

// componentes de un vector como valores escalares
static int vec_values(EvalCtx *c, const Value *v, Value *out, int max)
{
	Node *nodes[G3_MAT_MAX];
	if (v->kind == VAL_MAT) {
		int n = vec_len(v->m);
		if (n < 0 || n > max) return -1;
		for (int i = 0; i < n; i++) out[i] = val_num(v->m->e[i]);
		return n;
	}
	int n = vector_nodes(c, v, nodes, max);
	for (int i = 0; i < n; i++) {
		SymEnv env = {c->arena, c->set, ""};
		if (sym_from_node(&env, nodes[i], &out[i])) return -1;
	}
	return n;
}

static Value vec_dot_v(EvalCtx *c, const Value *u, const Value *v)
{
	Value a[G3_MAT_MAX], b[G3_MAT_MAX];
	int n = vec_values(c, u, a, G3_MAT_MAX), m = vec_values(c, v, b, G3_MAT_MAX);
	if (n < 0 || m < 0) return fail_v(c, E_TYPE, "Se esperaban vectores");
	if (n != m) return fail_v(c, E_DIM, "Vectores de distinta dimension");
	Value acc = val_num(num_int(0));
	for (int i = 0; i < n && !c->err; i++) acc = binop(c, N_ADD, acc, binop(c, N_MUL, a[i], b[i]));
	return acc;
}

static Value vec_norm_v(EvalCtx *c, const Value *u)
{
	Value d = vec_dot_v(c, u, u);
	if (c->err) return VNONE;
	if (d.kind == VAL_NUM) {
		Num r;
		return chk(c, num_func1(BI_SQRT, &d.n, c->set, &r), &r);
	}
	SymEnv env = {c->arena, c->set, ""};
	Value out;
	G3Err e = sym_call(&env, BI_SQRT, "sqrt", &d, 1, &out);
	return sym_res(c, e, &env, &out);
}

static Value vector_func(EvalCtx *c, BuiltinId id, const Value *a)
{
	switch (id) {
	case BI_DOT: return vec_dot_v(c, &a[0], &a[1]);
	case BI_NORM:
		if (a[0].kind == VAL_NUM || a[0].kind == VAL_EXPR) {
			SymEnv env = {c->arena, c->set, ""};
			Value out;
			if (a[0].kind == VAL_NUM) { Num r; return chk(c, num_func1(BI_ABS, &a[0].n, c->set, &r), &r); }
			G3Err e = sym_call(&env, BI_ABS, "abs", &a[0], 1, &out);
			return sym_res(c, e, &env, &out);
		}
		return vec_norm_v(c, &a[0]);
	case BI_UNIT: {
		Value nv = vec_norm_v(c, &a[0]);
		if (c->err) return VNONE;
		if (nv.kind == VAL_NUM && num_is_zero(&nv.n)) return fail_v(c, E_DIV0, "unit: vector nulo");
		return binop(c, N_DIV, a[0], nv);
	}
	case BI_ANGLE: {
		Value d = vec_dot_v(c, &a[0], &a[1]);
		if (c->err) return VNONE;
		Value n1 = vec_norm_v(c, &a[0]), n2 = vec_norm_v(c, &a[1]);
		if (c->err) return VNONE;
		if ((n1.kind == VAL_NUM && num_is_zero(&n1.n)) || (n2.kind == VAL_NUM && num_is_zero(&n2.n)))
			return fail_v(c, E_DOMAIN, "angulo con un vector nulo");
		Value cs = binop(c, N_DIV, d, binop(c, N_MUL, n1, n2));
		if (c->err) return VNONE;
		if (cs.kind == VAL_NUM) {
			if (cs.n.kind == NUM_REAL) {   // redondeo: |cos| apenas mayor que 1
				if (cs.n.re > 1 && cs.n.re < 1 + 1e-12) cs.n.re = 1;
				if (cs.n.re < -1 && cs.n.re > -1 - 1e-12) cs.n.re = -1;
			}
			Num r;
			return chk(c, num_func1(BI_ACOS, &cs.n, c->set, &r), &r);
		}
		SymEnv env = {c->arena, c->set, ""};
		Value out;
		G3Err e = sym_call(&env, BI_ACOS, "acos", &cs, 1, &out);
		return sym_res(c, e, &env, &out);
	}
	case BI_CROSS: {
		Value u[G3_MAT_MAX], v[G3_MAT_MAX];
		int n = vec_values(c, &a[0], u, G3_MAT_MAX), m = vec_values(c, &a[1], v, G3_MAT_MAX);
		if (n < 0 || m < 0) return fail_v(c, E_TYPE, "Se esperaban vectores");
		if (n != 3 || m != 3) return fail_v(c, E_DIM, "El producto vectorial solo esta definido en 3 dimensiones");
		Value r[3];
		static const int ix[3][2] = {{1, 2}, {2, 0}, {0, 1}};
		for (int i = 0; i < 3 && !c->err; i++)
			r[i] = binop(c, N_SUB, binop(c, N_MUL, u[ix[i][0]], v[ix[i][1]]), binop(c, N_MUL, u[ix[i][1]], v[ix[i][0]]));
		if (c->err) return VNONE;
		SymEnv env = {c->arena, c->set, ""};
		Value out;
		G3Err e = sym_matrix(&env, 1, 3, r, &out);
		return sym_res(c, e, &env, &out);
	}
	default: return fail_v(c, E_TYPE, NULL);
	}
}

static Value call_builtin(EvalCtx *c, const Node *n)
{
	const BuiltinInfo *bi = builtin_get((BuiltinId)n->bid);
	if (!bi) return fail_v(c, E_UNDEF, NULL);
	if (bi->flags & BF_SPECIAL) return special_form(c, n);
	Value a[4];
	for (int i = 0; i < n->nk && i < 4; i++) {
		a[i] = eval_node(c, n->k[i]);
		if (c->err) return VNONE;
		if (a[i].kind == VAL_TEXT) return fail_v(c, E_TYPE, "Argumento de texto no valido");
	}
	Num r;
	Matrix *m;
	int64_t k1, k2;
	BuiltinId id = bi->id;
	// vectores: misma ruta para componentes numéricas y simbólicas
	if (id == BI_DOT || id == BI_CROSS || id == BI_NORM || id == BI_UNIT || id == BI_ANGLE)
		return vector_func(c, id, a);
	bool any_sym = false;
	for (int i = 0; i < n->nk && i < 4; i++) any_sym |= val_is_sym(&a[i]);
	if (any_sym || id == BI_CHARPOLY) {
		SymEnv env = {c->arena, c->set, ""};
		Value out;
		G3Err e;
		switch (id) {
		case BI_DET: case BI_INV: case BI_TRANS: case BI_TRACE:
			e = sym_matfunc(&env, id, &a[0], &out);
			break;
		case BI_CHARPOLY:
			e = sym_charpoly(&env, &a[0], &out);
			break;
		default:
			if (bi->flags & BF_MATRIX && id != BI_ABS) {
				char m2[80];
				snprintf(m2, sizeof m2, "%s() no admite valores simbolicos", bi->name);
				return fail_v(c, E_TYPE, m2);
			}
			e = sym_call(&env, id, n->name, a, n->nk, &out);
			break;
		}
		return sym_res(c, e, &env, &out);
	}
	switch (id) {
	case BI_DET: if (!want_mat(c, &a[0])) return VNONE; return chk(c, mat_det(c->arena, a[0].m, &r), &r);
	case BI_INV:
		if (a[0].kind == VAL_NUM) { Num one = num_int(1); return chk(c, num_div(&one, &a[0].n, &r), &r); }
		return chk_m(c, mat_inverse(c->arena, a[0].m, &m), &m);
	case BI_TRANS: if (!want_mat(c, &a[0])) return VNONE; return chk_m(c, mat_transpose(c->arena, a[0].m, &m), &m);
	case BI_IDENT:
		if (!want_num(c, &a[0])) return VNONE;
		if (!num_is_int(&a[0].n, &k1)) return fail_v(c, E_ARGS, "ident(n): n entero");
		if (k1 < 1) return fail_v(c, E_DOMAIN, "ident(n): n >= 1");
		return chk_m(c, mat_identity(c->arena, (int)(k1 > 99 ? 99 : k1), &m), &m);
	case BI_ZEROS:
		if (!want_num(c, &a[0]) || !want_num(c, &a[1])) return VNONE;
		if (!num_is_int(&a[0].n, &k1) || !num_is_int(&a[1].n, &k2) || k1 < 1 || k2 < 1) return fail_v(c, E_ARGS, "zeros(f,c): enteros >= 1");
		if (k1 > G3_MAT_MAX || k2 > G3_MAT_MAX) return fail_v(c, E_LIMIT, "Matriz demasiado grande");
		m = mat_new(c->arena, (int)k1, (int)k2);
		return m ? val_mat(m) : fail_v(c, E_MEMORY, NULL);
	case BI_DOT:
		if (!want_mat(c, &a[0]) || !want_mat(c, &a[1])) return VNONE;
		return chk(c, vec_dot(a[0].m, a[1].m, &r), &r);
	case BI_CROSS:
		if (!want_mat(c, &a[0]) || !want_mat(c, &a[1])) return VNONE;
		return chk_m(c, vec_cross(c->arena, a[0].m, a[1].m, &m), &m);
	case BI_NORM:
		if (a[0].kind == VAL_NUM) return chk(c, num_func1(BI_ABS, &a[0].n, c->set, &r), &r);
		return chk(c, vec_norm(a[0].m, c->set, &r), &r);
	case BI_LINSOLVE:
		if (!want_mat(c, &a[0]) || !want_mat(c, &a[1])) return VNONE;
		return chk_m(c, mat_solve(c->arena, a[0].m, a[1].m, &m), &m);
	case BI_RREF:
		if (!want_mat(c, &a[0])) return VNONE;
		return chk_m(c, mat_rref(c->arena, a[0].m, &m, NULL), &m);
	case BI_RANK: {
		if (!want_mat(c, &a[0])) return VNONE;
		int rk;
		G3Err e = mat_rref(c->arena, a[0].m, NULL, &rk);
		{ Num nr = num_int(rk); return chk(c, e, &nr); }
	}
	case BI_TRACE:
		if (!want_mat(c, &a[0])) return VNONE;
		return chk(c, mat_trace(a[0].m, &r), &r);
	case BI_TOPOLAR:
	case BI_TORECT: {
		if (!want_num(c, &a[0])) return VNONE;
		Value v = a[0];
		v.cfmt = id == BI_TOPOLAR ? 2 : 1;
		return v;
	}
	case BI_EIGVALS: {
		if (!want_mat(c, &a[0])) return VNONE;
		static EigenResult er;
		char em[96];
		G3Err e = eigen_compute(c->arena, c->set, a[0].m, &er, em, sizeof em);
		if (e) return fail_v(c, e, em);
		if (er.any_numeric) { c->used_numeric = true; c->last_num.method = "Aberth (raices del polinomio caracteristico)"; }
		// todos reales y representables -> vector columna (con repeticiones por multiplicidad)
		bool simple = true;
		int total = 0;
		for (int i = 0; i < er.count; i++) { if (er.v[i].complex) simple = false; total += er.v[i].mult; }
		if (simple && total <= G3_MAT_MAX) {
			m = mat_new(c->arena, total, 1);
			if (!m) return fail_v(c, E_MEMORY, NULL);
			int k = 0;
			for (int i = 0; i < er.count; i++)
				for (int j = 0; j < er.v[i].mult; j++) {
					Num val;
					if (num_is_zero(&er.v[i].re2)) val = er.v[i].re;
					else num_add(&er.v[i].re, &er.v[i].re2, &val);   // a+√b: aproximación decimal
					m->e[k++] = val;
				}
			return val_mat(m);
		}
		// con complejos: texto
		char *buf = (char *)arena_alloc(c->arena, 400);
		if (!buf) return fail_v(c, E_MEMORY, NULL);
		size_t L = 0;
		buf[0] = 0;
		for (int i = 0; i < er.count && L < 380; i++) {
			char t[96];
			fmt_root(&er.v[i].re, &er.v[i].re2, &er.v[i].im, er.v[i].complex, c->set, false, t, sizeof t);
			L += (size_t)snprintf(buf + L, 400 - L, "%s%s", i ? ", " : "", t);
			if (er.v[i].mult > 1 && L < 380) L += (size_t)snprintf(buf + L, 400 - L, " (x%d)", er.v[i].mult);
		}
		Value tv = VNONE;
		tv.kind = VAL_TEXT;
		tv.text = buf;
		return tv;
	}
	case BI_APPROX:
		if (a[0].kind == VAL_MAT) {
			m = mat_clone(c->arena, a[0].m);
			if (!m) return fail_v(c, E_MEMORY, NULL);
			for (int i = 0; i < m->rows * m->cols; i++) m->e[i] = num_approx(&m->e[i]);
			return val_mat(m);
		}
		return val_num(num_approx(&a[0].n));
	case BI_FRAC: {
		if (!want_num(c, &a[0])) return VNONE;
		if (a[0].n.kind == NUM_EXACT) return a[0];
		double x;
		if (!want_real(c, &a[0], &x)) return VNONE;
		Rat q;
		char *buf = (char *)arena_alloc(c->arena, 64);
		if (!buf) return fail_v(c, E_MEMORY, NULL);
		if (!rat_from_double(x, 10000, 1e-10, &q)) return fail_v(c, E_DOMAIN, "Sin fraccion cercana (den <= 10000)");
		snprintf(buf, 64, "aprox. %lld/%lld (fraccion cercana)", (long long)q.p, (long long)q.q);
		Value v = VNONE;
		v.kind = VAL_TEXT;
		v.text = buf;
		return v;
	}
	default: break;
	}
	// escalares
	for (int i = 0; i < n->nk; i++)
		if (a[i].kind != VAL_NUM) return fail_v(c, E_TYPE, "Funcion escalar aplicada a matriz");
	if (n->nk == 1) return chk(c, num_func1(id, &a[0].n, c->set, &r), &r);
	Value res = chk(c, num_func2(id, &a[0].n, &a[1].n, c->set, &r), &r);
	if (id == BI_POLAR && c->set->cfmt == CPLX_AUTO) res.cfmt = 2;   // r∠θ se muestra en polar
	return res;
}

static Value call_user(EvalCtx *c, const Node *n, const UFunc *f)
{
	Value args[G3_MAX_PARAMS];
	for (int i = 0; i < n->nk; i++) {
		args[i] = eval_node(c, n->k[i]);
		if (c->err) return VNONE;
	}
	int saved = c->nloc, saved_base = c->loc_base;
	for (int i = 0; i < f->np; i++)
		if (!push_local(c, f->params[i], args[i])) return VNONE;
	// ámbito léxico: dentro del cuerpo solo son visibles sus parámetros
	// (los nombres libres se resuelven como variables globales)
	c->loc_base = saved;
	Value v = eval_node(c, f->body);
	c->loc_base = saved_base;
	c->nloc = saved;
	return v;
}

// Definición diferida (A := expr): se evalúa en cada uso con las variables
// globales actuales y con los nombres libres como símbolos.
static Value eval_lazy(EvalCtx *c, const UFunc *f)
{
	int saved_base = c->loc_base;
	bool saved_sym = c->symbolic;
	c->loc_base = c->nloc;      // el cuerpo no ve los locales de quien lo usa
	c->symbolic = true;
	Value v = eval_node(c, f->body);
	c->symbolic = saved_sym;
	c->loc_base = saved_base;
	return v;
}

// aplica un nodo unario (N_FACT, N_PCT, N_DEG) a una expresión simbólica
static Value sym_unary_node(EvalCtx *c, NodeType t, const Value *x)
{
	if (x->kind != VAL_EXPR) return fail_v(c, E_TYPE, NULL);
	Node *n = ast_un(c->arena, t, x->expr);
	if (!n) return fail_v(c, E_MEMORY, NULL);
	SymEnv env = {c->arena, c->set, ""};
	Value out;
	G3Err e = sym_from_node(&env, n, &out);
	return sym_res(c, e, &env, &out);
}

// ---------------------------------------------------------------- nodo

Value eval_node(EvalCtx *c, const Node *n)
{
	if (c->err) return VNONE;
	if (++c->steps > c->max_steps) return fail_v(c, E_LIMIT, "Calculo demasiado largo");
	if (++c->depth > G3_MAX_DEPTH) { c->depth--; return fail_v(c, E_RECURSION, "Recursion demasiado profunda"); }
	Value v = VNONE, x;
	Num r;
	switch (n->type) {
	case N_NUM:
		v = val_num(n->num);
		break;
	case N_VAR: {
		const Value *lv = find_local(c, n->name);
		if (lv) { v = *lv; break; }
		if (n->bid == CONST_PI) { v = val_num(num_pi()); break; }
		if (n->bid == CONST_E) { v = val_num(num_real(2.71828182845904523536)); break; }
		if (n->bid == CONST_I) { v = val_num(num_complex(0, 1)); break; }
		const Value *sv = symtab_get_var(c->st, n->name);
		if (sv) { v = *sv; break; }
		const UFunc *lf = symtab_get_func(c->st, n->name);
		if (lf && lf->np == 0) { v = eval_lazy(c, lf); break; }
		if (lf) { eval_fail(c, E_ARGS, "'%s' es una funcion: usa %s(...)", n->name, n->name); break; }
		if (c->symbolic && n->bid < 0 && !name_reserved(n->name)) {
			SymEnv env = {c->arena, c->set, ""};
			G3Err e = sym_symbol(&env, n->name, &v);
			if (e) v = fail_v(c, e, env.msg);
			break;
		}
		eval_fail(c, E_UNDEF, "'%s' no definida", n->name);
		break;
	}
	case N_CALL: {
		if (n->bid >= 0) { v = call_builtin(c, n); break; }
		const UFunc *f = symtab_get_func(c->st, n->name);
		if (f) {
			if (f->np != n->nk) { eval_fail(c, E_ARGS, "%s espera %d argumento(s)", f->name, f->np); break; }
			v = call_user(c, n, f);
			break;
		}
		// a(expr) con 'a' variable: multiplicación implícita
		const Value *lv = find_local(c, n->name);
		if (!lv) lv = symtab_get_var(c->st, n->name);
		if (lv && n->nk == 1) {
			x = eval_node(c, n->k[0]);
			if (!c->err) v = binop(c, N_MUL, *lv, x);
			break;
		}
		// modo simbólico: "a(x+1)" con 'a' libre es un producto
		if (c->symbolic && n->nk == 1 && !name_reserved(n->name)) {
			Value s;
			SymEnv env = {c->arena, c->set, ""};
			if (sym_symbol(&env, n->name, &s)) { v = fail_v(c, E_MEMORY, NULL); break; }
			x = eval_node(c, n->k[0]);
			if (!c->err) v = binop(c, N_MUL, s, x);
			break;
		}
		eval_fail(c, E_UNDEF, "Funcion '%s' no definida", n->name);
		break;
	}
	case N_NEG:
		x = eval_node(c, n->k[0]);
		if (c->err) break;
		if (x.kind == VAL_NUM) v = chk(c, num_neg(&x.n, &r), &r);
		else if (x.kind == VAL_MAT) { Matrix *m; v = chk_m(c, mat_neg(c->arena, x.m, &m), &m); }
		else if (val_is_sym(&x)) {
			SymEnv env = {c->arena, c->set, ""};
			Value out;
			G3Err e = sym_neg(&env, &x, &out);
			v = sym_res(c, e, &env, &out);
		}
		else v = fail_v(c, E_TYPE, NULL);
		break;
	case N_ADD: case N_SUB: case N_MUL: case N_DIV: case N_POW: {
		Value a = eval_node(c, n->k[0]);
		if (c->err) break;
		Value b = eval_node(c, n->k[1]);
		if (c->err) break;
		v = binop(c, (NodeType)n->type, a, b);
		break;
	}
	case N_FACT: case N_PCT: case N_DEG:
		x = eval_node(c, n->k[0]);
		if (c->err) break;
		if (x.kind == VAL_EXPR) { v = sym_unary_node(c, (NodeType)n->type, &x); break; }
		if (x.kind != VAL_NUM) { v = fail_v(c, E_TYPE, NULL); break; }
		if (n->type == N_FACT) v = chk(c, num_fact(&x.n, &r), &r);
		else if (n->type == N_PCT) { Num h = num_int(100); v = chk(c, num_div(&x.n, &h, &r), &r); }
		else v = chk(c, num_degree(&x.n, c->set, &r), &r);
		break;
	case N_MAT: {
		Matrix *m = mat_new(c->arena, n->rows, n->cols);
		Value *cells = (Value *)arena_alloc(c->arena, sizeof(Value) * (size_t)n->nk);
		if (!m || !cells) { v = fail_v(c, E_MEMORY, NULL); break; }
		bool any_sym = false;
		for (int i = 0; i < n->nk && !c->err; i++) {
			x = eval_node(c, n->k[i]);
			if (c->err) break;
			if (x.kind == VAL_EXPR) { any_sym = true; cells[i] = x; continue; }
			if (x.kind != VAL_NUM) { eval_fail(c, E_TYPE, "Elementos de matriz escalares"); break; }
			if (x.n.kind == NUM_COMPLEX) { eval_fail(c, E_TYPE, "Matrices complejas no soportadas"); break; }
			m->e[i] = x.n;
			cells[i] = x;
		}
		if (c->err) break;
		if (any_sym) {
			SymEnv env = {c->arena, c->set, ""};
			Value out;
			G3Err e = sym_matrix(&env, n->rows, n->cols, cells, &out);
			v = sym_res(c, e, &env, &out);
		} else v = val_mat(m);
		break;
	}
	}
	c->depth--;
	if (c->err) return VNONE;
	return v;
}

// ---------------------------------------------------------------- ejecución

void calc_execute(const char *src, const G3Settings *s, SymTable *st, Arena *arena, CalcResult *out)
{
	memset(out, 0, sizeof *out);
	ParseEnv env = {0};
	env.is_known = symtab_is_known;
	env.ud = st;
	Stmt stmt;
	ParseResult pr;
	if (!parse_stmt(src, &env, arena, &stmt, &pr)) {
		out->err = pr.err ? pr.err : E_SYNTAX;
		if (pr.msg[0]) snprintf(out->msg, sizeof out->msg, "%s (pos %d)", pr.msg, pr.pos + 1);
		else g3_strlcpy(out->msg, g3_err_name(out->err), sizeof out->msg);
		return;
	}
	out->kind = stmt.kind;
	g3_strlcpy(out->name, stmt.name, sizeof out->name);

	if (stmt.kind == ST_FUNCDEF) {
		// el texto del cuerpo es lo que sigue al primer '='
		const char *body = strchr(src, '=');
		out->err = symtab_def_func(st, stmt.name, stmt.nparams, (const char (*)[G3_NAME_MAX])stmt.params,
		                           body + 1, out->msg, sizeof out->msg);
		if (!out->err) {
			if (stmt.nparams == 0) snprintf(out->msg, sizeof out->msg, "%s definida (se evalua al usarla)", stmt.name);
			else snprintf(out->msg, sizeof out->msg, "Funcion %s definida", stmt.name);
		}
		out->exact = true;
		return;
	}
	if (stmt.kind == ST_EQUATION) {
		out->err = E_SYNTAX;
		g3_strlcpy(out->msg, "Ecuacion: usa el modo Ecuaciones", sizeof out->msg);
		return;
	}

	EvalCtx c;
	eval_init(&c, s, st, arena);
	Value v = eval_node(&c, stmt.lhs);
	if (c.err) {
		out->err = c.err;
		g3_strlcpy(out->msg, c.msg[0] ? c.msg : g3_err_name(c.err), sizeof out->msg);
		out->numeric = c.used_numeric;
		out->num = c.last_num;
		return;
	}
	out->v = v;
	out->exact = value_is_exact(&v) && !c.used_numeric;
	out->numeric = c.used_numeric;
	out->num = c.last_num;
	if (stmt.kind == ST_ASSIGN && val_is_sym(&v)) {
		// un valor simbólico se guarda como definición diferida con su forma normal
		char *txt = (char *)arena_alloc(arena, G3_EXPR_MAX + 1);
		if (!txt) { out->err = E_MEMORY; g3_strlcpy(out->msg, g3_err_name(E_MEMORY), sizeof out->msg); return; }
		fmt_value(&v, s, false, true, txt, G3_EXPR_MAX + 1);
		if (strlen(txt) >= G3_EXPR_MAX) {
			out->err = E_LIMIT;
			g3_strlcpy(out->msg, "Expresion simbolica demasiado larga para guardarla", sizeof out->msg);
			return;
		}
		out->err = symtab_def_func(st, stmt.name, 0, NULL, txt, out->msg, sizeof out->msg);
	} else if (stmt.kind == ST_ASSIGN) {
		out->err = symtab_set_var(st, stmt.name, &v);
		if (out->err) g3_strlcpy(out->msg, g3_err_name(out->err), sizeof out->msg);
	} else if (v.kind != VAL_TEXT && !val_is_sym(&v)) {
		symtab_set_ans(st, &v);
	}
}
