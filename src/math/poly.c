#include "math/poly.h"
#include "core/builtins.h"
#include "math/rational.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void poly_ctx_init(PolyCtx *c, Arena *a, const G3Settings *s)
{
	memset(c, 0, sizeof *c);
	c->a = a;
	c->s = s;
}

static void perr(PolyCtx *c, G3Err e, const char *m)
{
	if (c->err) return;
	c->err = e;
	snprintf(c->msg, sizeof c->msg, "%s", m);
}

static Poly p_zero(void) { Poly p = {0, NULL}; return p; }

static Poly p_alloc(PolyCtx *c, int n)
{
	Poly p = {0, NULL};
	if (n <= 0) return p;
	p.t = (Mono *)arena_alloc(c->a, sizeof(Mono) * (size_t)n);
	if (!p.t) perr(c, E_MEMORY, "Sin memoria para el c\xC3\xA1lculo simb\xC3\xB3lico");
	return p;
}

static Poly p_const(PolyCtx *c, Num v)
{
	if (num_is_zero(&v)) return p_zero();
	Poly p = p_alloc(c, 1);
	if (!p.t) return p;
	memset(&p.t[0], 0, sizeof(Mono));
	p.t[0].c = v;
	p.n = 1;
	if (v.kind != NUM_EXACT) c->approx = true;
	return p;
}

static int deg(const Mono *m)
{
	int d = 0;
	for (int i = 0; i < POLY_MAX_ATOMS; i++) d += m->e[i];
	return d;
}

// orden: grado total descendente, después lexicográfico descendente
static int mono_cmp(const void *pa, const void *pb)
{
	const Mono *a = (const Mono *)pa, *b = (const Mono *)pb;
	int da = deg(a), db = deg(b);
	if (da != db) return db - da;
	for (int i = 0; i < POLY_MAX_ATOMS; i++)
		if (a->e[i] != b->e[i]) return (int)b->e[i] - (int)a->e[i];
	return 0;
}

static bool same_exp(const Mono *a, const Mono *b) { return memcmp(a->e, b->e, POLY_MAX_ATOMS) == 0; }

static bool tiny(const Num *x, double scale)
{
	if (x->kind == NUM_EXACT) return x->p == 0;
	double v = x->kind == NUM_COMPLEX ? hypot(x->re, x->im) : fabs(x->re);
	return v <= 1e-13 * (scale > 1 ? scale : 1);
}

// ordena, agrupa términos semejantes y elimina los nulos
static void p_norm(PolyCtx *c, Poly *p)
{
	if (p->n <= 0) { p->n = 0; return; }
	qsort(p->t, (size_t)p->n, sizeof(Mono), mono_cmp);
	double scale = 0;
	int k = 0;
	for (int i = 0; i < p->n; i++) {
		if (k > 0 && same_exp(&p->t[k - 1], &p->t[i])) {
			Num s;
			if (num_add(&p->t[k - 1].c, &p->t[i].c, &s)) { perr(c, E_OVERFLOW, "Desbordamiento en coeficientes"); return; }
			p->t[k - 1].c = s;
		} else p->t[k++] = p->t[i];
	}
	for (int i = 0; i < k; i++) {
		double v = fabs(num_to_double(&p->t[i].c));
		if (v > scale) scale = v;
		if (p->t[i].c.kind != NUM_EXACT) c->approx = true;
	}
	int m = 0;
	for (int i = 0; i < k; i++)
		if (!tiny(&p->t[i].c, scale)) p->t[m++] = p->t[i];
	p->n = m;
	if (p->n > POLY_MAX_TERMS) perr(c, E_LIMIT, "Resultado simb\xC3\xB3lico demasiado grande");
}

static Poly p_add(PolyCtx *c, const Poly *x, const Poly *y, bool sub)
{
	Poly r = p_alloc(c, x->n + y->n);
	if (c->err || (!r.t && x->n + y->n)) return p_zero();
	for (int i = 0; i < x->n; i++) r.t[r.n++] = x->t[i];
	for (int i = 0; i < y->n; i++) {
		r.t[r.n] = y->t[i];
		if (sub) num_neg(&y->t[i].c, &r.t[r.n].c);
		r.n++;
	}
	p_norm(c, &r);
	return r;
}

static Poly p_mul(PolyCtx *c, const Poly *x, const Poly *y)
{
	if (x->n == 0 || y->n == 0) return p_zero();
	long cnt = (long)x->n * y->n;
	c->work += cnt;
	if (cnt > (long)POLY_MAX_TERMS * 16 || c->work > POLY_WORK) {
		perr(c, E_LIMIT, "Resultado simb\xC3\xB3lico demasiado grande");
		return p_zero();
	}
	Poly r = p_alloc(c, (int)cnt);
	if (!r.t) return p_zero();
	for (int i = 0; i < x->n; i++)
		for (int j = 0; j < y->n; j++) {
			Mono *m = &r.t[r.n++];
			if (num_mul(&x->t[i].c, &y->t[j].c, &m->c)) { perr(c, E_OVERFLOW, "Desbordamiento en coeficientes"); return p_zero(); }
			for (int k = 0; k < POLY_MAX_ATOMS; k++) {
				int e = x->t[i].e[k] + y->t[j].e[k];
				if (e > POLY_MAX_EXP) { perr(c, E_LIMIT, "Exponente simb\xC3\xB3lico demasiado alto"); return p_zero(); }
				m->e[k] = (uint8_t)e;
			}
		}
	p_norm(c, &r);
	return r;
}

static Poly p_scale(PolyCtx *c, const Poly *x, const Num *k, bool divide)
{
	Poly r = p_alloc(c, x->n);
	if (!r.t) return p_zero();
	for (int i = 0; i < x->n; i++) {
		r.t[i] = x->t[i];
		G3Err e = divide ? num_div(&x->t[i].c, k, &r.t[i].c) : num_mul(&x->t[i].c, k, &r.t[i].c);
		if (e) { perr(c, e, g3_err_name(e)); return p_zero(); }
	}
	r.n = x->n;
	p_norm(c, &r);
	return r;
}

static bool p_equal(const Poly *x, const Poly *y)
{
	if (x->n != y->n) return false;
	for (int i = 0; i < x->n; i++) {
		if (!same_exp(&x->t[i], &y->t[i])) return false;
		const Num *a = &x->t[i].c, *b = &y->t[i].c;
		if (a->kind != b->kind) return false;
		if (a->kind == NUM_EXACT) { if (a->p != b->p || a->q != b->q || a->rad != b->rad || a->pik != b->pik) return false; }
		else if (a->re != b->re || a->im != b->im) return false;
	}
	return true;
}

static bool p_is_const(const Poly *p)
{
	return p->n == 0 || (p->n == 1 && deg(&p->t[0]) == 0);
}

int poly_degree_in(const Poly *p, int atom)
{
	int d = 0;
	for (int i = 0; i < p->n; i++) if (p->t[i].e[atom] > d) d = p->t[i].e[atom];
	return d;
}

// ------------------------------------------------------------------ RatF

static RatF rf_make(Poly num, Poly den) { RatF f = {num, den}; return f; }

static void rf_simplify(PolyCtx *c, RatF *f)
{
	if (c->err) return;
	if (f->den.n == 0) { perr(c, E_DIV0, "Divisi\xC3\xB3n por cero"); return; }
	if (f->num.n == 0) { f->den = p_const(c, num_int(1)); return; }
	// factor monomio común
	for (int k = 0; k < POLY_MAX_ATOMS; k++) {
		int m = 255;
		for (int i = 0; i < f->num.n; i++) if (f->num.t[i].e[k] < m) m = f->num.t[i].e[k];
		for (int i = 0; i < f->den.n; i++) if (f->den.t[i].e[k] < m) m = f->den.t[i].e[k];
		if (m > 0 && m < 255) {
			for (int i = 0; i < f->num.n; i++) f->num.t[i].e[k] -= (uint8_t)m;
			for (int i = 0; i < f->den.n; i++) f->den.t[i].e[k] -= (uint8_t)m;
		}
	}
	p_norm(c, &f->num);
	p_norm(c, &f->den);
	// denominador con coeficiente principal 1
	Num lead = f->den.t[0].c;
	if (!(num_is_rational(&lead) && lead.p == 1 && lead.q == 1)) {
		f->num = p_scale(c, &f->num, &lead, true);
		f->den = p_scale(c, &f->den, &lead, true);
	}
	if (p_equal(&f->num, &f->den)) {
		f->num = p_const(c, num_int(1));
		f->den = p_const(c, num_int(1));
	}
}

RatF rf_const(PolyCtx *c, Num v)
{
	return rf_make(p_const(c, v), p_const(c, num_int(1)));
}

static int atom_index(PolyCtx *c, const char *key, const Node *node)
{
	for (int i = 0; i < c->natoms; i++)
		if (!strcmp(c->key[i], key)) return i;
	if (c->natoms >= POLY_MAX_ATOMS) { perr(c, E_LIMIT, "Demasiadas variables simb\xC3\xB3licas (m\xC3\xA1x. 8)"); return -1; }
	if (strlen(key) >= sizeof c->key[0]) { perr(c, E_LIMIT, "Subexpresi\xC3\xB3n simb\xC3\xB3lica demasiado larga"); return -1; }
	int i = c->natoms++;
	snprintf(c->key[i], sizeof c->key[i], "%s", key);
	c->atom[i] = node ? ast_clone(c->a, node) : ast_var(c->a, key);
	if (!c->atom[i]) { perr(c, E_MEMORY, "Sin memoria"); return -1; }
	return i;
}

static RatF rf_atom_idx(PolyCtx *c, int i)
{
	if (i < 0) return rf_const(c, num_int(0));
	Poly p = p_alloc(c, 1);
	if (!p.t) return rf_const(c, num_int(0));
	memset(&p.t[0], 0, sizeof(Mono));
	p.t[0].c = num_int(1);
	p.t[0].e[i] = 1;
	p.n = 1;
	return rf_make(p, p_const(c, num_int(1)));
}

RatF rf_atom_name(PolyCtx *c, const char *name)
{
	return rf_atom_idx(c, atom_index(c, name, NULL));
}

int rf_find_atom(const PolyCtx *c, const char *name)
{
	for (int i = 0; i < c->natoms; i++) if (!strcmp(c->key[i], name)) return i;
	return -1;
}

RatF rf_add(PolyCtx *c, const RatF *x, const RatF *y)
{
	RatF r;
	if (p_equal(&x->den, &y->den)) r = rf_make(p_add(c, &x->num, &y->num, false), x->den);
	else {
		Poly a = p_mul(c, &x->num, &y->den), b = p_mul(c, &y->num, &x->den);
		r = rf_make(p_add(c, &a, &b, false), p_mul(c, &x->den, &y->den));
	}
	rf_simplify(c, &r);
	return r;
}

RatF rf_neg(PolyCtx *c, const RatF *x)
{
	Num m1 = num_int(-1);
	RatF r = rf_make(p_scale(c, &x->num, &m1, false), x->den);
	return r;
}

RatF rf_sub(PolyCtx *c, const RatF *x, const RatF *y)
{
	RatF ny = rf_neg(c, y);
	return rf_add(c, x, &ny);
}

RatF rf_mul(PolyCtx *c, const RatF *x, const RatF *y)
{
	RatF r = rf_make(p_mul(c, &x->num, &y->num), p_mul(c, &x->den, &y->den));
	rf_simplify(c, &r);
	return r;
}

RatF rf_div(PolyCtx *c, const RatF *x, const RatF *y)
{
	if (y->num.n == 0) { perr(c, E_DIV0, "Divisi\xC3\xB3n por cero"); return rf_const(c, num_int(0)); }
	RatF r = rf_make(p_mul(c, &x->num, &y->den), p_mul(c, &x->den, &y->num));
	rf_simplify(c, &r);
	return r;
}

RatF rf_powi(PolyCtx *c, const RatF *x, int64_t k)
{
	if (k == 0) {
		if (rf_is_zero(x)) { perr(c, E_DOMAIN, "0^0 no definido"); return rf_const(c, num_int(0)); }
		return rf_const(c, num_int(1));
	}
	if (k > POLY_MAX_EXP || k < -POLY_MAX_EXP) { perr(c, E_LIMIT, "Exponente simb\xC3\xB3lico demasiado alto"); return *x; }
	RatF base = *x, r = rf_const(c, num_int(1));
	int64_t m = k < 0 ? -k : k;
	while (m && !c->err) {
		if (m & 1) r = rf_mul(c, &r, &base);
		m >>= 1;
		if (m) base = rf_mul(c, &base, &base);
	}
	if (k < 0) {
		RatF one = rf_const(c, num_int(1));
		r = rf_div(c, &one, &r);
	}
	return r;
}

bool rf_is_zero(const RatF *f) { return f->num.n == 0; }

bool rf_is_const(const RatF *f, Num *out)
{
	if (!p_is_const(&f->num) || !p_is_const(&f->den) || f->den.n == 0) return false;
	if (out) {
		if (f->num.n == 0) *out = num_int(0);
		else if (num_div(&f->num.t[0].c, &f->den.t[0].c, out)) return false;
	}
	return true;
}

bool rf_equal(const RatF *x, const RatF *y)
{
	return p_equal(&x->num, &y->num) && p_equal(&x->den, &y->den);
}

// ------------------------------------------------------------------ AST -> RatF

static RatF opaque(PolyCtx *c, const Node *n)
{
	char key[160];
	if (!ast_print(n, key, sizeof key)) { perr(c, E_LIMIT, "Subexpresi\xC3\xB3n simb\xC3\xB3lica demasiado larga"); return rf_const(c, num_int(0)); }
	return rf_atom_idx(c, atom_index(c, key, n));
}

RatF rf_from_node(PolyCtx *c, const Node *n)
{
	RatF zero = rf_const(c, num_int(0));
	if (c->err || !n) return zero;
	RatF a, b;
	Num v;
	switch (n->type) {
	case N_NUM:
		if (n->num.kind == NUM_COMPLEX) { perr(c, E_TYPE, "Complejos simb\xC3\xB3licos no admitidos"); return zero; }
		return rf_const(c, n->num);
	case N_VAR:
		if (n->bid == CONST_PI) return rf_const(c, num_pi());
		if (n->bid == CONST_I) { perr(c, E_TYPE, "Complejos simb\xC3\xB3licos no admitidos"); return zero; }
		return rf_atom_idx(c, atom_index(c, n->name, n));   // también "e" (átomo)
	case N_NEG:
		a = rf_from_node(c, n->k[0]);
		return rf_neg(c, &a);
	case N_ADD: case N_SUB: case N_MUL: case N_DIV:
		a = rf_from_node(c, n->k[0]);
		b = rf_from_node(c, n->k[1]);
		if (c->err) return zero;
		return n->type == N_ADD ? rf_add(c, &a, &b) : n->type == N_SUB ? rf_sub(c, &a, &b)
		     : n->type == N_MUL ? rf_mul(c, &a, &b) : rf_div(c, &a, &b);
	case N_POW: {
		RatF ex = rf_from_node(c, n->k[1]);
		if (c->err) return zero;
		Num k;
		int64_t ki;
		if (rf_is_const(&ex, &k) && num_is_int(&k, &ki)) {
			a = rf_from_node(c, n->k[0]);
			return rf_powi(c, &a, ki);
		}
		a = rf_from_node(c, n->k[0]);
		if (c->err) return zero;
		Num base;
		if (rf_is_const(&a, &base) && rf_is_const(&ex, &k)) {   // potencia numérica (p. ej. 2^(1/2))
			if (num_pow(&base, &k, c->s, &v)) { perr(c, E_DOMAIN, "Potencia no definida"); return zero; }
			return rf_const(c, v);
		}
		return opaque(c, n);
	}
	case N_PCT: {
		a = rf_from_node(c, n->k[0]);
		RatF h = rf_const(c, num_int(100));
		return rf_div(c, &a, &h);
	}
	case N_DEG: {
		a = rf_from_node(c, n->k[0]);
		if (c->s && c->s->angle == ANG_DEG) return a;
		Num f = num_pi(), d180 = num_int(180), q;
		num_div(&f, &d180, &q);
		RatF k = rf_const(c, q);
		return rf_mul(c, &a, &k);
	}
	case N_CALL: {
		// función predefinida con argumentos constantes: se evalúa (exacta si se puede)
		if (n->bid >= 0 && (n->nk == 1 || n->nk == 2)) {
			const BuiltinInfo *bi = builtin_get((BuiltinId)n->bid);
			if (bi && !(bi->flags & (BF_SPECIAL | BF_MATRIX))) {
				Num args[2];
				bool all = true;
				for (int i = 0; i < n->nk && all; i++) {
					RatF t = rf_from_node(c, n->k[i]);
					if (c->err) return zero;
					all = rf_is_const(&t, &args[i]);
				}
				if (all) {
					G3Err e = n->nk == 1 ? num_func1((BuiltinId)n->bid, &args[0], c->s, &v)
					                      : num_func2((BuiltinId)n->bid, &args[0], &args[1], c->s, &v);
					if (e) { perr(c, e, g3_err_name(e)); return zero; }
					if (v.kind == NUM_COMPLEX) { perr(c, E_TYPE, "Complejos simb\xC3\xB3licos no admitidos"); return zero; }
					return rf_const(c, v);
				}
			}
		}
		// átomo opaco con los argumentos normalizados (clave canónica)
		Node *m = ast_new(c->a, N_CALL, n->nk);
		if (!m) { perr(c, E_MEMORY, "Sin memoria"); return zero; }
		Node **kids = m->k;
		*m = *n;
		m->k = kids;
		for (int i = 0; i < n->nk; i++) {
			RatF t = rf_from_node(c, n->k[i]);
			m->k[i] = rf_to_node(c, &t);
			if (c->err) return zero;
		}
		return opaque(c, m);
	}
	case N_FACT:
		a = rf_from_node(c, n->k[0]);
		if (rf_is_const(&a, &v)) {
			Num r;
			if (num_fact(&v, &r)) { perr(c, E_DOMAIN, "Factorial no definido"); return zero; }
			return rf_const(c, r);
		}
		return opaque(c, n);
	case N_MAT:
		perr(c, E_TYPE, "Matriz donde se esperaba un escalar");
		return zero;
	}
	return zero;
}

// ------------------------------------------------------------------ RatF -> AST

static Node *mk(PolyCtx *c, Node *n)
{
	if (!n) perr(c, E_MEMORY, "Sin memoria");
	return n;
}

static Node *term_node(PolyCtx *c, const Mono *m, bool *neg)
{
	Num coef = m->c;
	*neg = num_sign(&coef) < 0;
	if (*neg) num_neg(&coef, &coef);
	// producto asociado por la izquierda: coef*a*b (se imprime sin paréntesis)
	bool one = num_is_rational(&coef) && coef.p == 1 && coef.q == 1;
	Node *prod = one ? NULL : mk(c, ast_num(c->a, coef));
	// factores en orden alfabético de su texto (a*lambda, b*c)
	int order[POLY_MAX_ATOMS];
	for (int k = 0; k < c->natoms; k++) {
		int j = k;
		while (j > 0 && strcmp(c->key[order[j - 1]], c->key[k]) > 0) { order[j] = order[j - 1]; j--; }
		order[j] = k;
	}
	for (int kk = 0; kk < c->natoms; kk++) {
		int k = order[kk];
		if (!m->e[k]) continue;
		Node *f = ast_clone(c->a, c->atom[k]);
		if (m->e[k] > 1) f = mk(c, ast_bin(c->a, N_POW, f, ast_num(c->a, num_int(m->e[k]))));
		prod = prod ? mk(c, ast_bin(c->a, N_MUL, prod, f)) : f;
		if (c->err) return NULL;
	}
	if (!prod) return mk(c, ast_num(c->a, coef));
	return prod;
}

static Node *poly_node(PolyCtx *c, const Poly *p)
{
	if (p->n == 0) return mk(c, ast_num(c->a, num_int(0)));
	Node *acc = NULL;
	for (int i = 0; i < p->n && !c->err; i++) {
		bool neg;
		Node *t = term_node(c, &p->t[i], &neg);
		if (!t) return NULL;
		if (!acc) acc = neg ? mk(c, ast_un(c->a, N_NEG, t)) : t;
		else acc = mk(c, ast_bin(c->a, neg ? N_SUB : N_ADD, acc, t));
	}
	return acc;
}

Node *rf_to_node(PolyCtx *c, const RatF *f)
{
	if (c->err) return NULL;
	bool den_one = p_is_const(&f->den) && f->den.n == 1 && num_is_rational(&f->den.t[0].c) &&
	               f->den.t[0].c.p == 1 && f->den.t[0].c.q == 1;
	if (den_one) return poly_node(c, &f->num);
	// con denominador polinómico, los denominadores de los coeficientes racionales
	// pasan abajo: 1/2/x -> 1/(2*x) (misma fracción, presentación más clara)
	RatF g = *f;
	int64_t L = 1;
	bool all_rat = true;
	for (int pass = 0; pass < 2 && all_rat; pass++) {
		const Poly *p = pass ? &f->den : &f->num;
		for (int i = 0; i < p->n && all_rat; i++) {
			const Num *k = &p->t[i].c;
			if (!num_is_rational(k)) { all_rat = false; break; }
			int64_t gg = rat_gcd(L, k->q);
			if (!i64_mul(L / gg, k->q, &L) || L > 1000000) all_rat = false;
		}
	}
	if (all_rat && L > 1) {
		Num Ln = num_int(L);
		g.num = p_scale(c, &f->num, &Ln, false);
		g.den = p_scale(c, &f->den, &Ln, false);
	}
	Node *num = poly_node(c, &g.num);
	Node *den = poly_node(c, &g.den);
	if (!num || !den) return NULL;
	return mk(c, ast_bin(c->a, N_DIV, num, den));
}

Node *sym_normalize(Arena *a, const G3Settings *s, const Node *n, G3Err *err, char *msg, size_t msgn)
{
	PolyCtx c;
	poly_ctx_init(&c, a, s);
	RatF f = rf_from_node(&c, n);
	Node *r = c.err ? NULL : rf_to_node(&c, &f);
	if (c.err || !r) {
		if (err) *err = c.err ? c.err : E_MEMORY;
		if (msg && msgn) snprintf(msg, msgn, "%s", c.msg[0] ? c.msg : g3_err_name(c.err));
		return NULL;
	}
	if (err) *err = E_OK;
	return r;
}
