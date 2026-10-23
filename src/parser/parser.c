#include "parser/parser.h"
#include "core/builtins.h"
#include "math/rational.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>

// ------------------------------------------------------------------ léxico

typedef enum {
	T_END, T_NUM, T_IDENT,
	T_PLUS, T_MINUS, T_STAR, T_SLASH, T_CARET,
	T_LP, T_RP, T_LB, T_RB, T_COMMA, T_SEMI,
	T_BANG, T_PCT, T_DEGREE, T_SQRT, T_SQUARE, T_EQ, T_DEFINE, T_ANGLE,
} TokType;

typedef struct {
	uint8_t type;
	int16_t pos;
	char name[G3_NAME_MAX];
	Num num;
} Token;

#define MAX_TOKENS 256

typedef struct {
	Token tok[MAX_TOKENS];
	int n, i;
	const ParseEnv *env;
	Arena *arena;
	ParseResult *res;
	int nodes;
	int depth;
	// parámetros de la función que se está definiendo
	int nparams;
	const char (*params)[G3_NAME_MAX];
} P;

static bool fail(P *p, G3Err e, int pos, const char *msg)
{
	if (p->res->err == E_OK) {
		p->res->err = e;
		p->res->pos = pos;
		g3_strlcpy(p->res->msg, msg, sizeof p->res->msg);
	}
	return false;
}

static bool is_ident_start(unsigned char c) { return isalpha(c) || c == '_'; }
static bool is_ident_char(unsigned char c) { return isalnum(c) || c == '_'; }

// literal decimal -> exacto si cabe en int64; si no, real
static Num make_number(const char *s, int len)
{
	char buf[64];
	if (len >= (int)sizeof buf) len = sizeof buf - 1;
	memcpy(buf, s, len);
	buf[len] = 0;
	int64_t mant = 0, scale = 0;
	bool ok = true, dot = false;
	int i = 0;
	for (; buf[i] && buf[i] != 'e' && buf[i] != 'E'; i++) {
		if (buf[i] == '.') { dot = true; continue; }
		int d = buf[i] - '0';
		if (!i64_mul(mant, 10, &mant) || !i64_add(mant, d, &mant)) { ok = false; break; }
		if (dot) scale--;
	}
	if (ok && (buf[i] == 'e' || buf[i] == 'E')) {
		long ex = strtol(buf + i + 1, NULL, 10);
		if (ex > 40 || ex < -40) ok = false;
		else scale += ex;
	}
	if (ok) {
		int64_t f;
		if (scale >= 0) {
			if (i64_pow(10, scale, &f) && i64_mul(mant, f, &mant)) return num_int(mant);
		} else if (i64_pow(10, -scale, &f)) {
			return num_rat(mant, f);
		}
	}
	return num_real(strtod(buf, NULL));
}

static bool lex(P *p, const char *src)
{
	const unsigned char *s = (const unsigned char *)src;
	size_t len = strlen(src);
	if (len > G3_EXPR_MAX) return fail(p, E_LIMIT, 0, "Expresion demasiado larga");
	size_t i = 0;
	p->n = 0;
	while (1) {
		while (s[i] == ' ' || s[i] == '\t') i++;
		if (p->n >= MAX_TOKENS - 1) return fail(p, E_LIMIT, (int)i, "Demasiados simbolos");
		Token *t = &p->tok[p->n];
		memset(t, 0, sizeof *t);
		t->pos = (int16_t)i;
		unsigned char c = s[i];
		if (!c) { t->type = T_END; p->n++; return true; }
		if (isdigit(c) || (c == '.' && isdigit(s[i + 1]))) {
			size_t st = i;
			bool dot = false;
			while (isdigit(s[i]) || (s[i] == '.' && !dot)) { if (s[i] == '.') dot = true; i++; }
			if (s[i] == '.') return fail(p, E_SYNTAX, (int)i, "Numero mal formado");
			if ((s[i] == 'e' || s[i] == 'E') &&
			    (isdigit(s[i + 1]) || ((s[i + 1] == '-' || s[i + 1] == '+') && isdigit(s[i + 2])))) {
				i += 2;
				while (isdigit(s[i])) i++;
			}
			t->type = T_NUM;
			t->num = make_number((const char *)s + st, (int)(i - st));
			p->n++;
			continue;
		}
		if (is_ident_start(c)) {
			size_t st = i;
			while (is_ident_char(s[i])) i++;
			if (i - st >= G3_NAME_MAX) return fail(p, E_NAME, (int)st, "Nombre demasiado largo");
			t->type = T_IDENT;
			memcpy(t->name, s + st, i - st);
			t->name[i - st] = 0;
			p->n++;
			continue;
		}
		// UTF-8 de 2 y 3 bytes
		if (c == 0xCF && s[i + 1] == 0x80) { t->type = T_IDENT; strcpy(t->name, "pi"); i += 2; p->n++; continue; } // π
		if (c == 0xC2 && s[i + 1] == 0xB0) { t->type = T_DEGREE; i += 2; p->n++; continue; } // °
		if (c == 0xC2 && s[i + 1] == 0xB2) { t->type = T_SQUARE; i += 2; p->n++; continue; } // ²
		if (c == 0xC3 && s[i + 1] == 0x97) { t->type = T_STAR; i += 2; p->n++; continue; } // ×
		if (c == 0xC3 && s[i + 1] == 0xB7) { t->type = T_SLASH; i += 2; p->n++; continue; } // ÷
		if (c == 0xC2 && s[i + 1] == 0xB7) { t->type = T_STAR; i += 2; p->n++; continue; } // ·
		if (c == 0xE2 && s[i + 1] == 0x88 && s[i + 2] == 0x9A) { t->type = T_SQRT; i += 3; p->n++; continue; } // √
		if (c == 0xE2 && s[i + 1] == 0x88 && s[i + 2] == 0xA0) { t->type = T_ANGLE; i += 3; p->n++; continue; } // ∠
		if (c == 0xE2 && s[i + 1] == 0x88 && s[i + 2] == 0x92) { t->type = T_MINUS; i += 3; p->n++; continue; } // −
		switch (c) {
		case '+': t->type = T_PLUS; break;
		case '-': t->type = T_MINUS; break;
		case '*': t->type = T_STAR; break;
		case '/': t->type = T_SLASH; break;
		case '^': t->type = T_CARET; break;
		case '(': t->type = T_LP; break;
		case ')': t->type = T_RP; break;
		case '[': t->type = T_LB; break;
		case ']': t->type = T_RB; break;
		case ',': t->type = T_COMMA; break;
		case ';': t->type = T_SEMI; break;
		case '!': t->type = T_BANG; break;
		case '%': t->type = T_PCT; break;
		case '=': t->type = T_EQ; break;
		case ':':
			if (s[i + 1] != '=') return fail(p, E_SYNTAX, (int)i, "Se esperaba := (definicion)");
			t->type = T_DEFINE;
			i++;
			break;
		default: {
			char m[48];
			snprintf(m, sizeof m, "Caracter no valido en %d", (int)i + 1);
			return fail(p, E_SYNTAX, (int)i, m);
		}
		}
		i++;
		p->n++;
	}
}

// ------------------------------------------------------------------ AST

Node *ast_new(Arena *a, NodeType t, int nk)
{
	Node *n = (Node *)arena_alloc(a, sizeof(Node));
	if (!n) return NULL;
	memset(n, 0, sizeof *n);
	n->type = (uint8_t)t;
	n->nk = (uint8_t)nk;
	n->bid = -1;
	if (nk > 0) {
		n->k = (Node **)arena_alloc(a, sizeof(Node *) * nk);
		if (!n->k) return NULL;
		memset(n->k, 0, sizeof(Node *) * nk);
	}
	return n;
}

Node *ast_num(Arena *a, Num v)
{
	Node *n = ast_new(a, N_NUM, 0);
	if (n) n->num = v;
	return n;
}

Node *ast_var(Arena *a, const char *name)
{
	Node *n = ast_new(a, N_VAR, 0);
	if (n) {
		g3_strlcpy(n->name, name, sizeof n->name);
		n->bid = (int16_t)const_find(name);
	}
	return n;
}

Node *ast_bin(Arena *a, NodeType t, Node *l, Node *r)
{
	if (!l || !r) return NULL;
	Node *n = ast_new(a, t, 2);
	if (n) { n->k[0] = l; n->k[1] = r; }
	return n;
}

Node *ast_un(Arena *a, NodeType t, Node *x)
{
	if (!x) return NULL;
	Node *n = ast_new(a, t, 1);
	if (n) n->k[0] = x;
	return n;
}

Node *ast_clone(Arena *a, const Node *s)
{
	if (!s) return NULL;
	Node *n = ast_new(a, (NodeType)s->type, s->nk);
	if (!n) return NULL;
	Node **kids = n->k;
	*n = *s;
	n->k = kids;
	for (int i = 0; i < s->nk; i++) {
		n->k[i] = ast_clone(a, s->k[i]);
		if (!n->k[i]) return NULL;
	}
	return n;
}

Node *ast_subst(Arena *a, const Node *s, int np, const char (*params)[G3_NAME_MAX], Node *const *args)
{
	if (!s) return NULL;
	if (s->type == N_VAR) {
		for (int i = 0; i < np; i++)
			if (!strcmp(s->name, params[i])) return ast_clone(a, args[i]);
	}
	Node *n = ast_new(a, (NodeType)s->type, s->nk);
	if (!n) return NULL;
	Node **kids = n->k;
	*n = *s;
	n->k = kids;
	for (int i = 0; i < s->nk; i++) {
		n->k[i] = ast_subst(a, s->k[i], np, params, args);
		if (!n->k[i]) return NULL;
	}
	return n;
}

int ast_count(const Node *n)
{
	if (!n) return 0;
	int c = 1;
	for (int i = 0; i < n->nk; i++) c += ast_count(n->k[i]);
	return c;
}

bool ast_uses(const Node *n, const char *name)
{
	if (!n) return false;
	if ((n->type == N_VAR || n->type == N_CALL) && !strcmp(n->name, name)) return true;
	for (int i = 0; i < n->nk; i++)
		if (ast_uses(n->k[i], name)) return true;
	return false;
}

// ------------------------------------------------------------------ sintaxis

static Token *peek(P *p) { return &p->tok[p->i]; }
static Token *next(P *p) { Token *t = &p->tok[p->i]; if (t->type != T_END) p->i++; return t; }
static bool accept(P *p, TokType t) { if (peek(p)->type == t) { p->i++; return true; } return false; }

static Node *mk(P *p, Node *n)
{
	if (!n) { fail(p, E_MEMORY, peek(p)->pos, "Sin memoria para el analisis"); return NULL; }
	if (++p->nodes > G3_MAX_NODES) { fail(p, E_LIMIT, peek(p)->pos, "Expresion demasiado compleja"); return NULL; }
	return n;
}

static Node *parse_add(P *p);
static Node *parse_unary(P *p);
static Node *parse_postfix(P *p);

bool is_valid_name(const char *name)
{
	if (!name[0] || !is_ident_start((unsigned char)name[0])) return false;
	for (const char *c = name; *c; c++)
		if (!is_ident_char((unsigned char)*c)) return false;
	return strlen(name) < G3_NAME_MAX;
}

static bool name_known(P *p, const char *name)
{
	if (builtin_find(name) || const_find(name) != CONST_NONE || !strcmp(name, "Ans")) return true;
	for (int i = 0; i < p->nparams; i++) if (!strcmp(p->params[i], name)) return true;
	for (int i = 0; i < p->env->nlocals; i++) if (!strcmp(p->env->locals[i], name)) return true;
	if (p->env->is_known && p->env->is_known(p->env->ud, name)) return true;
	return false;
}

// ¿empieza este token un operando? (para multiplicación implícita)
static bool starts_operand(TokType t)
{
	return t == T_NUM || t == T_IDENT || t == T_LP || t == T_LB || t == T_SQRT;
}

static Node *parse_matrix(P *p, int pos)
{
	Node *el[G3_MAT_MAX * G3_MAT_MAX];
	int rows = 0, cols = -1, cnt = 0;
	bool nested = peek(p)->type == T_LB;
	while (1) {
		int c = 0;
		if (nested && !accept(p, T_LB)) { fail(p, E_SYNTAX, peek(p)->pos, "Se esperaba ["); return NULL; }
		while (1) {
			if (cnt >= G3_MAT_MAX * G3_MAT_MAX || c >= G3_MAT_MAX) {
				fail(p, E_LIMIT, peek(p)->pos, "Matriz demasiado grande");
				return NULL;
			}
			Node *e = parse_add(p);
			if (!e) return NULL;
			el[cnt++] = e;
			c++;
			if (!accept(p, T_COMMA)) break;
		}
		if (nested) {
			if (!accept(p, T_RB)) { fail(p, E_SYNTAX, peek(p)->pos, "Se esperaba ]"); return NULL; }
		}
		if (cols < 0) cols = c;
		else if (c != cols) { fail(p, E_DIM, pos, "Filas de distinta longitud"); return NULL; }
		rows++;
		if (rows > G3_MAT_MAX) { fail(p, E_LIMIT, pos, "Matriz demasiado grande"); return NULL; }
		if (nested) {
			if (accept(p, T_COMMA)) continue;
			break;
		}
		if (!accept(p, T_SEMI)) break;
	}
	if (!accept(p, T_RB)) { fail(p, E_SYNTAX, peek(p)->pos, "Se esperaba ]"); return NULL; }
	Node *m = mk(p, ast_new(p->arena, N_MAT, cnt));
	if (!m) return NULL;
	m->rows = (uint8_t)rows;
	m->cols = (uint8_t)cols;
	for (int i = 0; i < cnt; i++) m->k[i] = el[i];
	return m;
}

// separa un identificador desconocido de varias letras en un producto ("xy" -> x*y)
static Node *split_ident(P *p, const char *name, int pos)
{
	size_t n = strlen(name);
	for (size_t i = 0; i < n; i++) {
		char one[2] = {name[i], 0};
		if (!isalpha((unsigned char)name[i]) || !name_known(p, one)) return NULL;
	}
	Node *acc = NULL;
	for (size_t i = 0; i < n; i++) {
		char one[2] = {name[i], 0};
		Node *v = mk(p, ast_var(p->arena, one));
		if (!v) return NULL;
		acc = acc ? mk(p, ast_bin(p->arena, N_MUL, acc, v)) : v;
		if (!acc) return NULL;
	}
	(void)pos;
	return acc;
}

static Node *parse_primary(P *p)
{
	Token *t = next(p);
	switch (t->type) {
	case T_NUM:
		return mk(p, ast_num(p->arena, t->num));
	case T_IDENT: {
		if (peek(p)->type == T_LP) {
			const BuiltinInfo *bi = builtin_find(t->name);
			bool user_known = name_known(p, t->name);
			if (!bi && !user_known) {
				// "ab(" con a y b conocidos -> a*b*( ... )
				Node *sp = split_ident(p, t->name, t->pos);
				if (sp) return sp;
			}
			next(p);
			Node *args[16];
			int na = 0;
			if (peek(p)->type != T_RP) {
				while (1) {
					if (na >= 16) { fail(p, E_ARGS, peek(p)->pos, "Demasiados argumentos"); return NULL; }
					Node *a = parse_add(p);
					if (!a) return NULL;
					args[na++] = a;
					if (!accept(p, T_COMMA)) break;
				}
			}
			if (!accept(p, T_RP)) { fail(p, E_SYNTAX, peek(p)->pos, "Falta )"); return NULL; }
			if (bi && (na < bi->min_args || na > bi->max_args)) {
				char m[64];
				snprintf(m, sizeof m, "Uso: %s", bi->help);
				fail(p, E_ARGS, t->pos, m);
				return NULL;
			}
			Node *c = mk(p, ast_new(p->arena, N_CALL, na));
			if (!c) return NULL;
			g3_strlcpy(c->name, t->name, sizeof c->name);
			c->bid = bi ? (int16_t)bi->id : (int16_t)BI_NONE;
			for (int i = 0; i < na; i++) c->k[i] = args[i];
			return c;
		}
		if (builtin_find(t->name)) {
			char m[64];
			snprintf(m, sizeof m, "%s requiere (", t->name);
			fail(p, E_SYNTAX, t->pos, m);
			return NULL;
		}
		if (!name_known(p, t->name) && strlen(t->name) > 1) {
			Node *sp = split_ident(p, t->name, t->pos);
			if (sp) return sp;
		}
		return mk(p, ast_var(p->arena, t->name));
	}
	case T_LP: {
		Node *e = parse_add(p);
		if (!e) return NULL;
		if (!accept(p, T_RP)) { fail(p, E_SYNTAX, peek(p)->pos, "Falta )"); return NULL; }
		return e;
	}
	case T_LB:
		return parse_matrix(p, t->pos);
	case T_SQRT: {
		Node *x = parse_postfix(p);
		if (!x) return NULL;
		Node *c = mk(p, ast_new(p->arena, N_CALL, 1));
		if (!c) return NULL;
		strcpy(c->name, "sqrt");
		c->bid = BI_SQRT;
		c->k[0] = x;
		return c;
	}
	case T_END:
		fail(p, E_SYNTAX, t->pos, "Expresion incompleta");
		return NULL;
	case T_RP:
		fail(p, E_SYNTAX, t->pos, "Parentesis ) inesperado");
		return NULL;
	default:
		fail(p, E_SYNTAX, t->pos, "Simbolo inesperado");
		return NULL;
	}
}

static Node *parse_postfix(P *p)
{
	if (++p->depth > G3_MAX_DEPTH) { fail(p, E_LIMIT, peek(p)->pos, "Anidamiento excesivo"); return NULL; }
	Node *x = parse_primary(p);
	while (x) {
		TokType t = (TokType)peek(p)->type;
		if (t == T_BANG) { next(p); x = mk(p, ast_un(p->arena, N_FACT, x)); }
		else if (t == T_PCT) { next(p); x = mk(p, ast_un(p->arena, N_PCT, x)); }
		else if (t == T_DEGREE) { next(p); x = mk(p, ast_un(p->arena, N_DEG, x)); }
		else if (t == T_SQUARE) {
			next(p);
			Node *two = mk(p, ast_num(p->arena, num_int(2)));
			x = two ? mk(p, ast_bin(p->arena, N_POW, x, two)) : NULL;
		} else break;
	}
	p->depth--;
	return x;
}

static Node *parse_power(P *p)
{
	Node *b = parse_postfix(p);
	if (!b) return NULL;
	if (accept(p, T_CARET)) {
		Node *e = parse_unary(p);  // permite 2^-1 y es asociativa por la derecha
		if (!e) return NULL;
		return mk(p, ast_bin(p->arena, N_POW, b, e));
	}
	return b;
}

static Node *parse_unary(P *p)
{
	if (++p->depth > G3_MAX_DEPTH) { fail(p, E_LIMIT, peek(p)->pos, "Anidamiento excesivo"); return NULL; }
	Node *r;
	if (accept(p, T_MINUS)) {
		Node *x = parse_unary(p);
		r = x ? mk(p, ast_un(p->arena, N_NEG, x)) : NULL;
	} else if (accept(p, T_PLUS)) {
		r = parse_unary(p);
	} else {
		r = parse_power(p);
	}
	p->depth--;
	return r;
}

static Node *parse_mul(P *p)
{
	Node *l = parse_unary(p);
	while (l) {
		TokType t = (TokType)peek(p)->type;
		if (t == T_STAR || t == T_SLASH) {
			next(p);
			Node *r = parse_unary(p);
			if (!r) return NULL;
			l = mk(p, ast_bin(p->arena, t == T_STAR ? N_MUL : N_DIV, l, r));
		} else if (t == T_ANGLE) {
			// r∠θ: forma polar (θ en la unidad angular activa) = polar(r, θ)
			next(p);
			Node *r = parse_unary(p);
			if (!r) return NULL;
			Node *c = mk(p, ast_new(p->arena, N_CALL, 2));
			if (!c) return NULL;
			strcpy(c->name, "polar");
			c->bid = BI_POLAR;
			c->k[0] = l;
			c->k[1] = r;
			l = c;
		} else if (starts_operand(t)) {
			// multiplicación implícita; dos números seguidos no se admiten ("2 3")
			if (t == T_NUM && p->tok[p->i - 1].type == T_NUM) {
				fail(p, E_SYNTAX, peek(p)->pos, "Falta un operador");
				return NULL;
			}
			Node *r = parse_unary(p);
			if (!r) return NULL;
			l = mk(p, ast_bin(p->arena, N_MUL, l, r));
		} else break;
	}
	return l;
}

static Node *parse_add(P *p)
{
	if (++p->depth > G3_MAX_DEPTH) { fail(p, E_LIMIT, peek(p)->pos, "Anidamiento excesivo"); return NULL; }
	Node *l = parse_mul(p);
	while (l) {
		TokType t = (TokType)peek(p)->type;
		if (t != T_PLUS && t != T_MINUS) break;
		next(p);
		Node *r = parse_mul(p);
		if (!r) return NULL;
		l = mk(p, ast_bin(p->arena, t == T_PLUS ? N_ADD : N_SUB, l, r));
	}
	p->depth--;
	return l;
}

static void p_init(P *p, const ParseEnv *env, Arena *arena, ParseResult *res)
{
	static const ParseEnv empty = {0};
	p->i = 0;
	p->env = env ? env : &empty;
	p->arena = arena;
	p->res = res;
	p->nodes = 0;
	p->depth = 0;
	p->nparams = 0;
	p->params = NULL;
	memset(res, 0, sizeof *res);
}

static bool expect_end(P *p)
{
	if (peek(p)->type != T_END) {
		Token *t = peek(p);
		return fail(p, E_SYNTAX, t->pos, t->type == T_RP ? "Parentesis ) sobrante" : "Simbolo inesperado");
	}
	return true;
}

Node *parse_expr(const char *src, const ParseEnv *env, Arena *arena, ParseResult *res)
{
	static P p;   // el búfer de tokens es grande: no lo ponemos en la pila
	p_init(&p, env, arena, res);
	if (!lex(&p, src)) return NULL;
	if (p.tok[0].type == T_END) { fail(&p, E_SYNTAX, 0, "Expresion vacia"); return NULL; }
	Node *n = parse_add(&p);
	if (!n) return NULL;
	if (!expect_end(&p)) return NULL;
	return n;
}

bool parse_stmt(const char *src, const ParseEnv *env, Arena *arena, Stmt *out, ParseResult *res)
{
	static P p;
	p_init(&p, env, arena, res);
	memset(out, 0, sizeof *out);
	if (!lex(&p, src)) return false;
	if (p.tok[0].type == T_END) return fail(&p, E_SYNTAX, 0, "Expresion vacia");

	bool defs = !p.env->equations_only;
	// ¿asignación?  IDENT '=' expr
	if (defs && p.tok[0].type == T_IDENT && p.tok[1].type == T_EQ) {
		const char *nm = p.tok[0].name;
		if (name_reserved(nm)) return fail(&p, E_NAME, 0, "Nombre reservado");
		out->kind = ST_ASSIGN;
		g3_strlcpy(out->name, nm, sizeof out->name);
		p.i = 2;
		out->lhs = parse_add(&p);
		return out->lhs && expect_end(&p);
	}
	// ¿definición diferida?  IDENT ':=' expr  (se reevalúa en cada uso; símbolos libres)
	if (p.tok[0].type == T_IDENT && p.tok[1].type == T_DEFINE) {
		const char *nm = p.tok[0].name;
		if (name_reserved(nm)) return fail(&p, E_NAME, 0, "Nombre reservado");
		out->kind = ST_FUNCDEF;
		g3_strlcpy(out->name, nm, sizeof out->name);
		out->nparams = 0;
		p.i = 2;
		out->lhs = parse_add(&p);
		return out->lhs && expect_end(&p);
	}
	// ¿definición de función?  IDENT '(' IDENT {, IDENT} ')' '='
	if (defs && p.tok[0].type == T_IDENT && p.tok[1].type == T_LP && !builtin_find(p.tok[0].name)) {
		int j = 2, np = 0;
		bool ok = true;
		char params[G3_MAX_PARAMS][G3_NAME_MAX];
		while (1) {
			if (p.tok[j].type != T_IDENT || np >= G3_MAX_PARAMS) { ok = false; break; }
			g3_strlcpy(params[np++], p.tok[j].name, G3_NAME_MAX);
			j++;
			if (p.tok[j].type == T_COMMA) { j++; continue; }
			break;
		}
		if (ok && p.tok[j].type == T_RP && p.tok[j + 1].type == T_EQ) {
			const char *nm = p.tok[0].name;
			if (name_reserved(nm)) return fail(&p, E_NAME, 0, "Nombre reservado");
			for (int a = 0; a < np; a++) {
				if (name_reserved(params[a]) || !strcmp(params[a], nm))
					return fail(&p, E_NAME, p.tok[2].pos, "Parametro no valido");
				for (int b = 0; b < a; b++)
					if (!strcmp(params[a], params[b]))
						return fail(&p, E_NAME, p.tok[2].pos, "Parametro repetido");
			}
			out->kind = ST_FUNCDEF;
			g3_strlcpy(out->name, nm, sizeof out->name);
			out->nparams = np;
			memcpy(out->params, params, sizeof params);
			p.params = (const char (*)[G3_NAME_MAX])out->params;
			p.nparams = np;
			p.i = j + 2;
			out->lhs = parse_add(&p);
			return out->lhs && expect_end(&p);
		}
	}
	out->kind = ST_EXPR;
	out->lhs = parse_add(&p);
	if (!out->lhs) return false;
	if (accept(&p, T_EQ)) {
		out->kind = ST_EQUATION;
		out->rhs = parse_add(&p);
		if (!out->rhs) return false;
	}
	return expect_end(&p);
}
