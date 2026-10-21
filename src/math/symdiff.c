#include "math/symdiff.h"
#include "core/builtins.h"
#include <string.h>
#include <stdio.h>

typedef struct {
	Arena *a;
	const char *var;
	const G3Settings *s;
	G3Err err;
	char *msg;
	size_t msgn;
} D;

static Node *nfail(D *d, G3Err e, const char *m)
{
	if (!d->err) {
		d->err = e;
		if (d->msg && d->msgn) snprintf(d->msg, d->msgn, "%s", m);
	}
	return NULL;
}

static Node *num(D *d, Num v) { Node *n = ast_num(d->a, v); return n ? n : nfail(d, E_MEMORY, "Sin memoria"); }
static Node *inum(D *d, int64_t v) { return num(d, num_int(v)); }
static Node *bin(D *d, NodeType t, Node *l, Node *r) { if (!l || !r) return NULL; Node *n = ast_bin(d->a, t, l, r); return n ? n : nfail(d, E_MEMORY, "Sin memoria"); }
static Node *neg(D *d, Node *x) { if (!x) return NULL; Node *n = ast_un(d->a, N_NEG, x); return n ? n : nfail(d, E_MEMORY, "Sin memoria"); }
static Node *cl(D *d, const Node *x) { Node *n = ast_clone(d->a, x); return n ? n : nfail(d, E_MEMORY, "Sin memoria"); }
static Node *call1(D *d, const char *fn, Node *x)
{
	if (!x) return NULL;
	Node *n = ast_new(d->a, N_CALL, 1);
	if (!n) return nfail(d, E_MEMORY, "Sin memoria");
	g3_strlcpy(n->name, fn, sizeof n->name);
	const BuiltinInfo *bi = builtin_find(fn);
	n->bid = bi ? (int16_t)bi->id : (int16_t)BI_NONE;
	n->k[0] = x;
	return n;
}

static bool is_num(const Node *n, int64_t v)
{
	int64_t x;
	return n->type == N_NUM && num_is_int(&n->num, &x) && x == v;
}

// factor de la regla de la cadena para trigonométricas en grados: π/180
static Node *angle_factor(D *d, Node *x)
{
	if (d->s->angle != ANG_DEG) return x;
	Num f = num_pi();
	Num c180 = num_int(180), r;
	num_div(&f, &c180, &r);
	return bin(d, N_MUL, num(d, r), x);
}

static Node *inv_angle_factor(D *d, Node *x)
{
	if (d->s->angle != ANG_DEG) return x;
	Num c180 = num_int(180), pi = num_pi(), r;
	num_div(&c180, &pi, &r);
	return bin(d, N_MUL, num(d, r), x);
}

static Node *dv(D *d, const Node *n);

static Node *dcall(D *d, const Node *n)
{
	if (n->bid < 0) return nfail(d, E_UNDEF, "Funcion de usuario no expandida");
	if (n->nk != 1) {
		if (n->bid == BI_LOG && n->nk == 2 && !ast_uses(n->k[1], d->var)) {
			// log_b(u) = ln(u)/ln(b) -> u'/(u ln b)
			Node *du = dv(d, n->k[0]);
			return bin(d, N_DIV, du, bin(d, N_MUL, cl(d, n->k[0]), call1(d, "ln", cl(d, n->k[1]))));
		}
		return nfail(d, E_TYPE, "Derivada simbolica no disponible para esta funcion");
	}
	const Node *u = n->k[0];
	Node *du = dv(d, u);
	if (!du) return NULL;
	Node *U = cl(d, u);
	Node *r = NULL;
	switch ((BuiltinId)n->bid) {
	case BI_SIN: r = angle_factor(d, bin(d, N_MUL, call1(d, "cos", U), du)); break;
	case BI_COS: r = angle_factor(d, neg(d, bin(d, N_MUL, call1(d, "sin", U), du))); break;
	case BI_TAN: r = angle_factor(d, bin(d, N_DIV, du, bin(d, N_POW, call1(d, "cos", U), inum(d, 2)))); break;
	case BI_SEC: r = angle_factor(d, bin(d, N_MUL, bin(d, N_MUL, call1(d, "sec", U), call1(d, "tan", cl(d, u))), du)); break;
	case BI_CSC: r = angle_factor(d, neg(d, bin(d, N_MUL, bin(d, N_MUL, call1(d, "csc", U), call1(d, "cot", cl(d, u))), du))); break;
	case BI_COT: r = angle_factor(d, neg(d, bin(d, N_DIV, du, bin(d, N_POW, call1(d, "sin", U), inum(d, 2))))); break;
	case BI_ASIN: r = inv_angle_factor(d, bin(d, N_DIV, du, call1(d, "sqrt", bin(d, N_SUB, inum(d, 1), bin(d, N_POW, U, inum(d, 2)))))); break;
	case BI_ACOS: r = inv_angle_factor(d, neg(d, bin(d, N_DIV, du, call1(d, "sqrt", bin(d, N_SUB, inum(d, 1), bin(d, N_POW, U, inum(d, 2))))))); break;
	case BI_ATAN: r = inv_angle_factor(d, bin(d, N_DIV, du, bin(d, N_ADD, inum(d, 1), bin(d, N_POW, U, inum(d, 2))))); break;
	case BI_SINH: r = bin(d, N_MUL, call1(d, "cosh", U), du); break;
	case BI_COSH: r = bin(d, N_MUL, call1(d, "sinh", U), du); break;
	case BI_TANH: r = bin(d, N_DIV, du, bin(d, N_POW, call1(d, "cosh", U), inum(d, 2))); break;
	case BI_ASINH: r = bin(d, N_DIV, du, call1(d, "sqrt", bin(d, N_ADD, bin(d, N_POW, U, inum(d, 2)), inum(d, 1)))); break;
	case BI_ACOSH: r = bin(d, N_DIV, du, call1(d, "sqrt", bin(d, N_SUB, bin(d, N_POW, U, inum(d, 2)), inum(d, 1)))); break;
	case BI_ATANH: r = bin(d, N_DIV, du, bin(d, N_SUB, inum(d, 1), bin(d, N_POW, U, inum(d, 2)))); break;
	case BI_LN: r = bin(d, N_DIV, du, U); break;
	case BI_LOG: r = bin(d, N_DIV, du, bin(d, N_MUL, U, call1(d, "ln", inum(d, 10)))); break;
	case BI_EXP: r = bin(d, N_MUL, call1(d, "exp", U), du); break;
	case BI_SQRT: r = bin(d, N_DIV, du, bin(d, N_MUL, inum(d, 2), call1(d, "sqrt", U))); break;
	case BI_CBRT: r = bin(d, N_DIV, du, bin(d, N_MUL, inum(d, 3), bin(d, N_POW, call1(d, "cbrt", U), inum(d, 2)))); break;
	case BI_ABS: r = bin(d, N_MUL, call1(d, "sign", U), du); break;
	case BI_RAD: { Num f = num_pi(), c = num_int(180), q; num_div(&f, &c, &q); r = bin(d, N_MUL, num(d, q), du); break; }
	case BI_DEG: { Num c = num_int(180), f = num_pi(), q; num_div(&c, &f, &q); r = bin(d, N_MUL, num(d, q), du); break; }
	default:
		return nfail(d, E_TYPE, "Derivada simbolica no disponible para esta funcion");
	}
	return r;
}

static Node *dv(D *d, const Node *n)
{
	if (d->err) return NULL;
	switch (n->type) {
	case N_NUM: return inum(d, 0);
	case N_VAR: return inum(d, strcmp(n->name, d->var) == 0 ? 1 : 0);
	case N_NEG: return neg(d, dv(d, n->k[0]));
	case N_ADD: case N_SUB: return bin(d, (NodeType)n->type, dv(d, n->k[0]), dv(d, n->k[1]));
	case N_MUL: {
		const Node *u = n->k[0], *v = n->k[1];
		return bin(d, N_ADD, bin(d, N_MUL, dv(d, u), cl(d, v)), bin(d, N_MUL, cl(d, u), dv(d, v)));
	}
	case N_DIV: {
		const Node *u = n->k[0], *v = n->k[1];
		if (!ast_uses(v, d->var)) return bin(d, N_DIV, dv(d, u), cl(d, v));
		Node *num_ = bin(d, N_SUB, bin(d, N_MUL, dv(d, u), cl(d, v)), bin(d, N_MUL, cl(d, u), dv(d, v)));
		return bin(d, N_DIV, num_, bin(d, N_POW, cl(d, v), inum(d, 2)));
	}
	case N_POW: {
		const Node *u = n->k[0], *v = n->k[1];
		bool uv = ast_uses(u, d->var), vv = ast_uses(v, d->var);
		if (!uv && !vv) return inum(d, 0);
		if (!vv) {   // v·u^(v-1)·u'
			Node *vm1 = bin(d, N_SUB, cl(d, v), inum(d, 1));
			return bin(d, N_MUL, bin(d, N_MUL, cl(d, v), bin(d, N_POW, cl(d, u), vm1)), dv(d, u));
		}
		if (!uv)     // u^v·ln(u)·v'
			return bin(d, N_MUL, bin(d, N_MUL, cl(d, n), call1(d, "ln", cl(d, u))), dv(d, v));
		// u^v·(v'·ln(u) + v·u'/u)
		Node *t1 = bin(d, N_MUL, dv(d, v), call1(d, "ln", cl(d, u)));
		Node *t2 = bin(d, N_DIV, bin(d, N_MUL, cl(d, v), dv(d, u)), cl(d, u));
		return bin(d, N_MUL, cl(d, n), bin(d, N_ADD, t1, t2));
	}
	case N_PCT: return bin(d, N_DIV, dv(d, n->k[0]), inum(d, 100));
	case N_DEG: {
		if (d->s->angle == ANG_DEG) return dv(d, n->k[0]);
		Num f = num_pi(), c = num_int(180), q;
		num_div(&f, &c, &q);
		return bin(d, N_MUL, num(d, q), dv(d, n->k[0]));
	}
	case N_CALL:
		if (!ast_uses(n, d->var)) return inum(d, 0);
		return dcall(d, n);
	case N_FACT:
		if (!ast_uses(n, d->var)) return inum(d, 0);
		return nfail(d, E_TYPE, "Derivada de n! no disponible");
	case N_MAT:
		return nfail(d, E_TYPE, "Derivada de matrices no soportada");
	}
	return nfail(d, E_TYPE, "Nodo desconocido");
}

// ---------------------------------------------------------------- simplificación

static bool exact_num(const Node *n) { return n->type == N_NUM && n->num.kind == NUM_EXACT; }

static Node *simp(Arena *a, Node *n, const G3Settings *s, bool *changed)
{
	for (int i = 0; i < n->nk; i++) n->k[i] = simp(a, n->k[i], s, changed);
	Node *l = n->nk > 0 ? n->k[0] : NULL, *r = n->nk > 1 ? n->k[1] : NULL;
	Num v;
	switch (n->type) {
	case N_NEG:
		if (exact_num(l) && !num_neg(&l->num, &v)) { *changed = true; return ast_num(a, v); }
		if (l->type == N_NEG) { *changed = true; return l->k[0]; }
		break;
	case N_ADD:
	case N_SUB:
		if (exact_num(l) && exact_num(r)) {
			G3Err e = n->type == N_ADD ? num_add(&l->num, &r->num, &v) : num_sub(&l->num, &r->num, &v);
			if (!e && v.kind == NUM_EXACT) { *changed = true; return ast_num(a, v); }
		}
		if (is_num(r, 0)) { *changed = true; return l; }
		if (is_num(l, 0)) { *changed = true; return n->type == N_ADD ? r : ast_un(a, N_NEG, r); }
		if (r->type == N_NEG) { *changed = true; n->type = n->type == N_ADD ? N_SUB : N_ADD; n->k[1] = r->k[0]; return n; }
		if (exact_num(r) && num_sign(&r->num) < 0 && !num_neg(&r->num, &v)) {
			*changed = true;
			n->type = n->type == N_ADD ? N_SUB : N_ADD;
			n->k[1] = ast_num(a, v);
			return n;
		}
		break;
	case N_MUL:
		if (exact_num(l) && exact_num(r) && !num_mul(&l->num, &r->num, &v) && v.kind == NUM_EXACT) { *changed = true; return ast_num(a, v); }
		if (is_num(l, 0) || is_num(r, 0)) { *changed = true; return ast_num(a, num_int(0)); }
		if (is_num(l, 1)) { *changed = true; return r; }
		if (is_num(r, 1)) { *changed = true; return l; }
		if (is_num(l, -1)) { *changed = true; return ast_un(a, N_NEG, r); }
		if (is_num(r, -1)) { *changed = true; return ast_un(a, N_NEG, l); }
		if (l->type == N_NEG) { *changed = true; return ast_un(a, N_NEG, ast_bin(a, N_MUL, l->k[0], r)); }
		if (r->type == N_NEG) { *changed = true; return ast_un(a, N_NEG, ast_bin(a, N_MUL, l, r->k[0])); }
		// constante a la izquierda: x*3 -> 3*x ; 2*(3*x) -> 6*x
		if (exact_num(r) && !exact_num(l)) { *changed = true; n->k[0] = r; n->k[1] = l; return n; }
		if (exact_num(l) && r->type == N_MUL && exact_num(r->k[0]) &&
		    !num_mul(&l->num, &r->k[0]->num, &v) && v.kind == NUM_EXACT) {
			*changed = true;
			n->k[0] = ast_num(a, v);
			n->k[1] = r->k[1];
			return n;
		}
		break;
	case N_DIV:
		if (exact_num(l) && exact_num(r) && !num_is_zero(&r->num) && !num_div(&l->num, &r->num, &v) && v.kind == NUM_EXACT) { *changed = true; return ast_num(a, v); }
		if (is_num(l, 0) && !(r->type == N_NUM && num_is_zero(&r->num))) { *changed = true; return l; }
		if (is_num(r, 1)) { *changed = true; return l; }
		if (l->type == N_NEG) { *changed = true; return ast_un(a, N_NEG, ast_bin(a, N_DIV, l->k[0], r)); }
		break;
	case N_POW:
		if (is_num(r, 1)) { *changed = true; return l; }
		if (is_num(r, 0)) { *changed = true; return ast_num(a, num_int(1)); }
		if (exact_num(l) && exact_num(r) && !num_pow(&l->num, &r->num, s, &v) && v.kind == NUM_EXACT) { *changed = true; return ast_num(a, v); }
		break;
	default: break;
	}
	return n;
}

Node *sym_simplify(Arena *a, Node *n, const G3Settings *s)
{
	for (int pass = 0; pass < 12 && n; pass++) {
		bool changed = false;
		n = simp(a, n, s, &changed);
		if (a->failed) return NULL;
		if (!changed) break;
	}
	return n;
}

Node *sym_diff(Arena *a, const Node *n, const char *var, const G3Settings *s, G3Err *err, char *msg, size_t msgn)
{
	D d = {a, var, s, E_OK, msg, msgn};
	Node *r = dv(&d, n);
	if (!r || d.err) { *err = d.err ? d.err : E_MEMORY; return NULL; }
	r = sym_simplify(a, r, s);
	if (!r) { *err = E_MEMORY; if (msg && msgn) snprintf(msg, msgn, "Sin memoria"); return NULL; }
	if (ast_count(r) > 400) { *err = E_LIMIT; if (msg && msgn) snprintf(msg, msgn, "Resultado demasiado grande"); return NULL; }
	return r;
}
