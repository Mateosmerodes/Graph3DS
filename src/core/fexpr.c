#include "core/fexpr.h"
#include "core/builtins.h"
#include "math/numeric.h"
#include <math.h>
#include <string.h>
#include <stdio.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

enum {
	F_CONST, F_LOAD, F_ADD, F_SUB, F_MUL, F_DIV, F_POW, F_NEG,
	F_FUNC1, F_FUNC2, F_FACT,
	F_DERIV, F_INTEG, F_SUM, F_PROD,
};

typedef struct {
	FxProg *p;
	const G3Settings *s;
	SymTable *st;
	Arena *arena;
	int depth;           // profundidad de pila simulada
	int maxdepth;
	int nscope;
	const char *scope[FX_SLOTS];
	G3Err err;
	char *msg;
	size_t msgn;
	int inline_depth;
} Cmp;

static bool cfail(Cmp *c, G3Err e, const char *m)
{
	if (!c->err) {
		c->err = e;
		if (c->msg && c->msgn) snprintf(c->msg, c->msgn, "%s", m);
	}
	return false;
}

static bool emit(Cmp *c, uint8_t op, int delta, FxOp **out)
{
	if (c->p->n >= FX_MAX_OPS) return cfail(c, E_LIMIT, "Expresion demasiado compleja para graficar");
	FxOp *o = &c->p->ops[c->p->n++];
	memset(o, 0, sizeof *o);
	o->op = op;
	c->depth += delta;
	if (c->depth > c->maxdepth) c->maxdepth = c->depth;
	if (c->depth > FX_MAX_STACK - 4) return cfail(c, E_LIMIT, "Expresion demasiado anidada");
	if (out) *out = o;
	return true;
}

static bool emit_const(Cmp *c, double v)
{
	FxOp *o;
	if (!emit(c, F_CONST, 1, &o)) return false;
	o->c = v;
	return true;
}

static int find_slot(Cmp *c, const char *name)
{
	for (int i = c->nscope - 1; i >= 0; i--)
		if (c->scope[i] && !strcmp(c->scope[i], name)) return i;
	return -1;
}

static bool comp(Cmp *c, const Node *n);

static bool comp_special(Cmp *c, const Node *n)
{
	BuiltinId id = (BuiltinId)n->bid;
	const Node *v = n->k[1];
	if (v->type != N_VAR || name_reserved(v->name)) return cfail(c, E_ARGS, "Variable de integracion no valida");
	if (c->nscope >= FX_SLOTS) return cfail(c, E_LIMIT, "Demasiadas variables ligadas");
	// argumentos evaluados en el ámbito exterior
	for (int i = 2; i < n->nk; i++)
		if (!comp(c, n->k[i])) return false;
	int slot = c->nscope;
	uint8_t op = id == BI_DERIV ? F_DERIV : id == BI_INTEG ? F_INTEG : id == BI_SUM ? F_SUM : F_PROD;
	FxOp *o;
	int pops = n->nk - 2;
	if (!emit(c, op, 1 - pops, &o)) return false;
	int at = c->p->n;
	o->slot = (uint8_t)slot;
	c->scope[c->nscope++] = v->name;
	int saved_depth = c->depth;
	c->depth = 0;
	bool ok = comp(c, n->k[0]);
	c->depth = saved_depth;
	c->nscope--;
	if (!ok) return false;
	c->p->ops[at - 1].len = c->p->n - at;
	return true;
}

static bool comp(Cmp *c, const Node *n)
{
	if (c->err) return false;
	switch (n->type) {
	case N_NUM:
		if (n->num.kind == NUM_COMPLEX) return cfail(c, E_TYPE, "Constante compleja no graficable");
		return emit_const(c, num_to_double(&n->num));
	case N_VAR: {
		int sl = find_slot(c, n->name);
		if (sl >= 0) {
			FxOp *o;
			if (!emit(c, F_LOAD, 1, &o)) return false;
			o->slot = (uint8_t)sl;
			if (sl == 1) c->p->uses_y = true;
			return true;
		}
		if (n->bid == CONST_PI) return emit_const(c, M_PI);
		if (n->bid == CONST_E) return emit_const(c, 2.71828182845904523536);
		if (n->bid == CONST_I) return cfail(c, E_TYPE, "i no es graficable (valores complejos)");
		const UFunc *lf = symtab_get_func(c->st, n->name);
		if (lf && lf->np == 0) {   // definición diferida: se inserta su cuerpo
			if (++c->inline_depth > 16) return cfail(c, E_RECURSION, "Anidamiento de funciones excesivo");
			bool ok = comp(c, lf->body);
			c->inline_depth--;
			return ok;
		}
		const Value *sv = symtab_get_var(c->st, n->name);
		if (sv) {
			if (sv->kind != VAL_NUM || sv->n.kind == NUM_COMPLEX) return cfail(c, E_TYPE, "Variable no real");
			return emit_const(c, num_to_double(&sv->n));
		}
		char m[48];
		snprintf(m, sizeof m, "'%s' no definida", n->name);
		return cfail(c, E_UNDEF, m);
	}
	case N_NEG:
		return comp(c, n->k[0]) && emit(c, F_NEG, 0, NULL);
	case N_ADD: case N_SUB: case N_MUL: case N_DIV: case N_POW: {
		static const uint8_t map[] = {[N_ADD] = F_ADD, [N_SUB] = F_SUB, [N_MUL] = F_MUL, [N_DIV] = F_DIV, [N_POW] = F_POW};
		return comp(c, n->k[0]) && comp(c, n->k[1]) && emit(c, map[n->type], -1, NULL);
	}
	case N_FACT:
		return comp(c, n->k[0]) && emit(c, F_FACT, 0, NULL);
	case N_PCT:
		return comp(c, n->k[0]) && emit_const(c, 0.01) && emit(c, F_MUL, -1, NULL);
	case N_DEG:
		if (c->s->angle == ANG_DEG) return comp(c, n->k[0]);
		return comp(c, n->k[0]) && emit_const(c, M_PI / 180.0) && emit(c, F_MUL, -1, NULL);
	case N_MAT:
		return cfail(c, E_TYPE, "Las matrices no son graficables");
	case N_CALL: {
		if (n->bid >= 0) {
			const BuiltinInfo *bi = builtin_get((BuiltinId)n->bid);
			if (!bi || !(bi->flags & BF_COMPILE)) {
				char m[56];
				snprintf(m, sizeof m, "%s() no es graficable", n->name);
				return cfail(c, E_TYPE, m);
			}
			if (bi->flags & BF_SPECIAL) return comp_special(c, n);
			for (int i = 0; i < n->nk; i++) if (!comp(c, n->k[i])) return false;
			FxOp *o;
			if (!emit(c, n->nk == 1 ? F_FUNC1 : F_FUNC2, 1 - n->nk, &o)) return false;
			o->id = n->bid;
			return true;
		}
		const UFunc *f = symtab_get_func(c->st, n->name);
		if (f) {
			if (f->np != n->nk) return cfail(c, E_ARGS, "Numero de argumentos incorrecto");
			if (++c->inline_depth > 16) return cfail(c, E_RECURSION, "Anidamiento de funciones excesivo");
			Node *args[G3_MAX_PARAMS];
			for (int i = 0; i < n->nk; i++) args[i] = n->k[i];
			Node *body = ast_subst(c->arena, f->body, f->np, (const char (*)[G3_NAME_MAX])f->params, args);
			if (!body) return cfail(c, E_MEMORY, "Sin memoria");
			bool ok = comp(c, body);
			c->inline_depth--;
			return ok;
		}
		// variable(expr) = producto implícito
		if (n->nk == 1 && (find_slot(c, n->name) >= 0 || symtab_get_var(c->st, n->name))) {
			Node tmp = *n;
			tmp.type = N_VAR;
			tmp.nk = 0;
			tmp.bid = -1;
			return comp(c, &tmp) && comp(c, n->k[0]) && emit(c, F_MUL, -1, NULL);
		}
		char m[48];
		snprintf(m, sizeof m, "Funcion '%s' no definida", n->name);
		return cfail(c, E_UNDEF, m);
	}
	}
	return cfail(c, E_TYPE, "Nodo no valido");
}

G3Err fx_compile_node(FxProg *p, const Node *n, int nvars, const char *const *vars,
                      const G3Settings *s, SymTable *st, Arena *arena, char *msg, size_t msgn)
{
	memset(p, 0, sizeof *p);
	p->angle = s->angle;
	Cmp c;
	memset(&c, 0, sizeof c);
	c.p = p; c.s = s; c.st = st; c.arena = arena; c.msg = msg; c.msgn = msgn;
	if (msg && msgn) msg[0] = 0;
	// slots 0 y 1 reservados para x e y aunque no se usen
	c.scope[0] = nvars > 0 ? vars[0] : NULL;
	c.scope[1] = nvars > 1 ? vars[1] : NULL;
	c.nscope = 2;
	comp(&c, n);
	return c.err;
}

G3Err fx_compile(FxProg *p, const char *src, int nvars, const char *const *vars,
                 const G3Settings *s, SymTable *st, char *msg, size_t msgn)
{
	static uint8_t buf[128 * 1024];
	Arena a;
	arena_init(&a, buf, sizeof buf);
	ParseEnv env = {0};
	env.is_known = symtab_is_known;
	env.ud = st;
	env.nlocals = nvars;
	for (int i = 0; i < nvars && i < 8; i++) env.locals[i] = vars[i];
	ParseResult pr;
	Node *n = parse_expr(src, &env, &a, &pr);
	if (!n) {
		memset(p, 0, sizeof *p);
		if (msg && msgn) snprintf(msg, msgn, "%s", pr.msg);
		return pr.err ? pr.err : E_SYNTAX;
	}
	return fx_compile_node(p, n, nvars, vars, s, st, &a, msg, msgn);
}

// ---------------------------------------------------------------- ejecución

typedef struct { FxProg *p; int start, end, slot; double *slots; } Sub;

static double run(FxProg *p, int start, int end, double *slots);

static double sub_fn(void *ud, double x, G3Err *err)
{
	Sub *s = (Sub *)ud;
	if (--s->p->budget < 0) { *err = E_LIMIT; return NAN; }
	double saved = s->slots[s->slot];
	s->slots[s->slot] = x;
	double r = run(s->p, s->start, s->end, s->slots);
	s->slots[s->slot] = saved;
	return r;
}

static double run(FxProg *p, int start, int end, double *slots)
{
	double st[FX_MAX_STACK];
	int sp = 0;
	for (int i = start; i < end; i++) {
		const FxOp *o = &p->ops[i];
		double a, b;
		switch (o->op) {
		case F_CONST: st[sp++] = o->c; break;
		case F_LOAD: st[sp++] = slots[o->slot]; break;
		case F_ADD: b = st[--sp]; st[sp - 1] += b; break;
		case F_SUB: b = st[--sp]; st[sp - 1] -= b; break;
		case F_MUL: b = st[--sp]; st[sp - 1] *= b; break;
		case F_DIV: b = st[--sp]; a = st[sp - 1]; st[sp - 1] = b == 0 ? NAN : a / b; break;
		case F_POW: b = st[--sp]; st[sp - 1] = rf_pow(st[sp - 1], b, NULL); break;
		case F_NEG: st[sp - 1] = -st[sp - 1]; break;
		case F_FUNC1: st[sp - 1] = rf_unary((BuiltinId)o->id, st[sp - 1], p->angle, NULL); break;
		case F_FUNC2: b = st[--sp]; st[sp - 1] = rf_binary((BuiltinId)o->id, st[sp - 1], b, p->angle, NULL); break;
		case F_FACT: st[sp - 1] = rf_fact(st[sp - 1], NULL); break;
		case F_DERIV: case F_INTEG: case F_SUM: case F_PROD: {
			Sub s = {p, i + 1, i + 1 + o->len, o->slot, slots};
			double res = NAN;
			if (o->op == F_DERIV) {
				a = st[--sp];
				NumResult r;
				if (nd_derivative(sub_fn, &s, a, &r) == E_OK) res = r.value;
			} else if (o->op == F_INTEG) {
				b = st[--sp]; a = st[--sp];
				NumResult r;
				if (nd_integrate(sub_fn, &s, a, b, 1e-8, 40, &r) == E_OK) res = r.value;
			} else {
				b = st[--sp]; a = st[--sp];
				if (a == floor(a) && b == floor(b) && b - a <= 10000) {
					G3Err e = E_OK;
					res = o->op == F_SUM ? 0.0 : 1.0;
					for (double k = a; k <= b && !e; k++) {
						double t = sub_fn(&s, k, &e);
						res = o->op == F_SUM ? res + t : res * t;
					}
					if (e) res = NAN;
				}
			}
			st[sp++] = res;
			i += o->len;
			break;
		}
		}
	}
	double r = sp ? st[sp - 1] : NAN;
	return isfinite(r) ? r : NAN;
}

double fx_eval(FxProg *p, double x, double y)
{
	double slots[FX_SLOTS] = {x, y};
	if (p->n == 0) return NAN;
	p->budget = 200000;
	return run(p, 0, p->n, slots);
}
