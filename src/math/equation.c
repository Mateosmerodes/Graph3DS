#include "math/equation.h"
#include "math/numeric.h"
#include "math/eigen.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

#define PMAX 4   // grado intermedio máximo en la extracción

typedef struct { Num c[PMAX + 1]; int deg; } Poly;

static void p_zero(Poly *p) { for (int i = 0; i <= PMAX; i++) p->c[i] = num_int(0); p->deg = 0; }

static void p_norm(Poly *p)
{
	while (p->deg > 0 && num_is_zero(&p->c[p->deg]) && p->c[p->deg].kind == NUM_EXACT) p->deg--;
}

static bool p_add(const Poly *a, const Poly *b, bool sub, Poly *r)
{
	Poly t;
	p_zero(&t);
	t.deg = a->deg > b->deg ? a->deg : b->deg;
	for (int i = 0; i <= t.deg; i++) {
		if (sub ? num_sub(&a->c[i], &b->c[i], &t.c[i]) : num_add(&a->c[i], &b->c[i], &t.c[i])) return false;
	}
	p_norm(&t);
	*r = t;
	return true;
}

static bool p_mul(const Poly *a, const Poly *b, Poly *r)
{
	if (a->deg + b->deg > PMAX) return false;
	Poly t;
	p_zero(&t);
	t.deg = a->deg + b->deg;
	for (int i = 0; i <= a->deg; i++)
		for (int j = 0; j <= b->deg; j++) {
			Num m;
			if (num_mul(&a->c[i], &b->c[j], &m) || num_add(&t.c[i + j], &m, &t.c[i + j])) return false;
		}
	p_norm(&t);
	*r = t;
	return true;
}

static bool poly_rec(EvalCtx *c, const Node *n, const char *var, Poly *out)
{
	if (c->err) return false;
	if (!ast_uses(n, var)) {
		// subexpresión constante: se evalúa (debe ser escalar real o exacto)
		Value v = eval_node(c, n);
		if (c->err || v.kind != VAL_NUM) return false;   // se admiten coeficientes complejos
		p_zero(out);
		out->c[0] = v.n;
		return true;
	}
	Poly a, b;
	switch (n->type) {
	case N_VAR:
		p_zero(out);
		out->deg = 1;
		out->c[1] = num_int(1);
		return true;
	case N_NEG: {
		if (!poly_rec(c, n->k[0], var, &a)) return false;
		Poly z; p_zero(&z);
		return p_add(&z, &a, true, out);
	}
	case N_ADD: case N_SUB:
		return poly_rec(c, n->k[0], var, &a) && poly_rec(c, n->k[1], var, &b) && p_add(&a, &b, n->type == N_SUB, out);
	case N_MUL:
		return poly_rec(c, n->k[0], var, &a) && poly_rec(c, n->k[1], var, &b) && p_mul(&a, &b, out);
	case N_DIV: {
		if (ast_uses(n->k[1], var)) return false;
		if (!poly_rec(c, n->k[0], var, &a) || !poly_rec(c, n->k[1], var, &b)) return false;
		if (num_is_zero(&b.c[0])) { eval_fail(c, E_DIV0, NULL); return false; }
		for (int i = 0; i <= a.deg; i++) if (num_div(&a.c[i], &b.c[0], &a.c[i])) return false;
		*out = a;
		return true;
	}
	case N_POW: {
		if (ast_uses(n->k[1], var)) return false;
		Value e = eval_node(c, n->k[1]);
		int64_t k;
		if (c->err || e.kind != VAL_NUM || !num_is_int(&e.n, &k) || k < 0 || k > PMAX) { c->err = E_OK; return false; }
		if (!poly_rec(c, n->k[0], var, &a)) return false;
		Poly r; p_zero(&r); r.c[0] = num_int(1);
		for (int64_t i = 0; i < k; i++) if (!p_mul(&r, &a, &r)) return false;
		*out = r;
		return true;
	}
	case N_PCT: {
		if (!poly_rec(c, n->k[0], var, &a)) return false;
		Num h = num_int(100);
		for (int i = 0; i <= a.deg; i++) if (num_div(&a.c[i], &h, &a.c[i])) return false;
		*out = a;
		return true;
	}
	default:
		return false;
	}
}

bool eq_poly(EvalCtx *c, const Node *n, const char *var, Num *coef, int maxdeg, int *deg)
{
	Poly p;
	size_t mk = arena_mark(c->arena);
	bool ok = poly_rec(c, n, var, &p);
	if (c->err) { arena_release(c->arena, mk); return false; }
	if (!ok || p.deg > maxdeg) return false;
	for (int i = 0; i <= maxdeg; i++) coef[i] = i <= p.deg ? p.c[i] : num_int(0);
	*deg = p.deg;
	return true;
}

static void add_exact_root(EqSolution *o, Num re, Num im, bool complex)
{
	if (o->nroots >= EQ_MAX_ROOTS) return;
	EqRoot *r = &o->roots[o->nroots++];
	r->re = re;
	r->re2 = num_int(0);
	r->im = im;
	r->complex = complex;
	r->exact = re.kind == NUM_EXACT && im.kind == NUM_EXACT;
	r->mult = 1;
	r->residual = 0;
}

static G3Err solve_poly(EvalCtx *c, EqSolution *o)
{
	const G3Settings *s = c->set;
	Num *k = o->coef;
	G3Err e;
	if (o->degree == 0) {
		if (num_is_zero(&k[0])) { o->status = EQ_ALL_X; snprintf(o->note, sizeof o->note, "Identidad: cualquier valor es solucion"); }
		else { o->status = EQ_NO_SOLUTION; snprintf(o->note, sizeof o->note, "Contradiccion: no hay solucion"); }
		snprintf(o->method, sizeof o->method, "Simplificacion algebraica");
		return E_OK;
	}
	if (o->degree == 1) {
		Num r, nk0;
		if ((e = num_neg(&k[0], &nk0)) || (e = num_div(&nk0, &k[1], &r))) return e;
		add_exact_root(o, r, num_int(0), false);
		o->status = EQ_SOLVED;
		snprintf(o->method, sizeof o->method, "Ecuacion lineal: x = -c0/c1");
		return E_OK;
	}
	// cuadrática a x^2 + b x + c
	Num a = k[2], b = k[1], cc = k[0];
	Num b2, ac, ac4, D, four = num_int(4), two = num_int(2), a2, nb;
	if ((e = num_mul(&b, &b, &b2)) || (e = num_mul(&a, &cc, &ac)) || (e = num_mul(&four, &ac, &ac4)) ||
	    (e = num_sub(&b2, &ac4, &D)) || (e = num_mul(&two, &a, &a2)) || (e = num_neg(&b, &nb)))
		return e;
	snprintf(o->method, sizeof o->method, "Formula cuadratica (D = b^2-4ac)");
	o->status = EQ_SOLVED;
	int sg = num_sign(&D);
	if (sg == 0 && (D.kind == NUM_EXACT || fabs(num_to_double(&D)) == 0)) {
		Num r;
		if ((e = num_div(&nb, &a2, &r))) return e;
		add_exact_root(o, r, num_int(0), false);
		snprintf(o->note, sizeof o->note, "Raiz doble (D = 0)");
		return E_OK;
	}
	if (sg > 0) {
		Num sq, p1, p2, r1, r2;
		if ((e = num_func1(BI_SQRT, &D, s, &sq))) return e;
		if ((e = num_sub(&nb, &sq, &p1)) || (e = num_add(&nb, &sq, &p2))) return e;
		if ((e = num_div(&p1, &a2, &r1)) || (e = num_div(&p2, &a2, &r2))) return e;
		if (num_cmp(&r1, &r2) > 0) { Num t = r1; r1 = r2; r2 = t; }
		// si la suma exacta no fue posible (formas distintas), el resultado es aproximado
		add_exact_root(o, r1, num_int(0), false);
		add_exact_root(o, r2, num_int(0), false);
		return E_OK;
	}
	// D < 0: raíces complejas conjugadas re ± im·i
	Num nD, sq, re, im;
	if ((e = num_neg(&D, &nD)) || (e = num_func1(BI_SQRT, &nD, s, &sq))) return e;
	if ((e = num_div(&nb, &a2, &re)) || (e = num_div(&sq, &a2, &im))) return e;
	if (num_sign(&im) < 0) num_neg(&im, &im);
	Num mim;
	num_neg(&im, &mim);
	add_exact_root(o, re, mim, true);
	add_exact_root(o, re, im, true);
	snprintf(o->note, sizeof o->note, "D < 0: raices complejas conjugadas");
	return E_OK;
}

G3Err eq_solve(EvalCtx *c, const Node *lhs, const Node *rhs, const char *var,
               double a, double b, EqSolution *o)
{
	memset(o, 0, sizeof *o);
	o->degree = -1;
	Node *L = eval_inline_user(c, lhs, 0);
	if (!L) return c->err ? c->err : E_MEMORY;
	Node *f = L;
	if (rhs) {
		Node *R = eval_inline_user(c, rhs, 0);
		if (!R) return c->err ? c->err : E_MEMORY;
		f = ast_bin(c->arena, N_SUB, L, R);
		if (!f) return E_MEMORY;
	}
	if (!ast_uses(f, var)) {
		// sin la variable: o identidad o contradicción
		Value v = eval_node(c, f);
		if (c->err) return c->err;
		if (v.kind != VAL_NUM) return E_TYPE;
		o->degree = 0;
		o->coef[0] = v.n;
		return solve_poly(c, o);
	}
	int deg;
	if (eq_poly(c, f, var, o->coef, 4, &deg)) {
		o->degree = deg;
		bool cplx = false;
		for (int k = 0; k <= deg; k++) if (o->coef[k].kind == NUM_COMPLEX) cplx = true;
		if (deg <= 2 && !cplx) {
			G3Err e = solve_poly(c, o);
			for (int i = 0; i < o->nroots; i++) o->roots[i].mult = 1;
			if (o->nroots == 1 && deg == 2) o->roots[0].mult = 2;   // raíz doble
			return e;
		}
		PolyRoots pr;
		G3Err e = poly_roots_num(o->coef, deg, c->set, &pr);
		if (e) return e;
		for (int i = 0; i < pr.count && o->nroots < EQ_MAX_ROOTS; i++) {
			EqRoot *r = &o->roots[o->nroots++];
			r->re = pr.r[i].re;
			r->re2 = pr.r[i].re2;
			r->im = pr.r[i].im;
			r->complex = pr.r[i].complex;
			r->exact = pr.r[i].exact;
			r->mult = pr.r[i].mult;
			r->residual = pr.r[i].residual;
		}
		o->status = EQ_SOLVED;
		snprintf(o->method, sizeof o->method, "Polinomio de grado %d%s: %.40s", deg, cplx ? " (coef. complejos)" : "", pr.method);
		if (pr.any_numeric) snprintf(o->note, sizeof o->note, "Ra\xC3\xAD" "ces num\xC3\xA9ricas verificadas por sustituci\xC3\xB3n");
		return E_OK;
	}
	if (c->err) return c->err;

	// numérico
	RealClosure rc = {c, f, var};
	double roots[EQ_MAX_ROOTS];
	unsigned flags;
	G3Err herr;
	int n = nd_find_roots(eval_real_closure, &rc, a, b, 400, c->set->tol, c->set->max_iter,
	                      roots, EQ_MAX_ROOTS, &flags, &herr);
	if (herr) return herr;
	snprintf(o->method, sizeof o->method, "Numerico en [%g, %g]: muestreo+biseccion+Newton", a, b);
	for (int i = 0; i < n; i++) {
		EqRoot *r = &o->roots[o->nroots++];
		r->re = num_real(roots[i]);
		r->im = num_int(0);
		r->exact = false;
		G3Err e2 = E_OK;
		r->residual = fabs(eval_real_closure(&rc, roots[i], &e2));
	}
	o->status = n > 0 ? EQ_SOLVED : EQ_NONE_FOUND;
	if (n == 0) snprintf(o->note, sizeof o->note, "No se hallaron raices en el intervalo");
	if (flags & NR_SUSPECT_POLE) snprintf(o->note, sizeof o->note, "Se descartaron discontinuidades (polos)");
	if (flags & NR_MAXITER) snprintf(o->note, sizeof o->note, "Puede haber mas raices (limite %d)", EQ_MAX_ROOTS);
	return E_OK;
}

G3Err eq_solve_text(const char *src, const char *var, double a, double b,
                    const G3Settings *s, SymTable *st, Arena *arena, EqSolution *out,
                    char *msg, size_t msgn)
{
	ParseEnv env = {0};
	env.is_known = symtab_is_known;
	env.ud = st;
	env.nlocals = 1;
	env.locals[0] = var;
	env.equations_only = true;
	Stmt stmt;
	ParseResult pr;
	if (msg && msgn) msg[0] = 0;
	if (!parse_stmt(src, &env, arena, &stmt, &pr)) {
		if (msg) snprintf(msg, msgn, "%s", pr.msg);
		return pr.err ? pr.err : E_SYNTAX;
	}
	const Node *lhs = stmt.lhs, *rhs = stmt.rhs;
	EvalCtx c;
	eval_init(&c, s, st, arena);
	G3Err e = eq_solve(&c, lhs, rhs, var, a, b, out);
	if (e && msg) snprintf(msg, msgn, "%s", c.msg[0] ? c.msg : g3_err_name(e));
	return e;
}
