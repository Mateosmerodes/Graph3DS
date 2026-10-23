// Impresión del AST como texto analizable (usado por la derivación simbólica
// y por la persistencia de funciones).
#include "parser/ast.h"
#include "core/format.h"
#include <stdio.h>
#include <string.h>

typedef struct { char *buf; size_t size, len; bool ok; } Out;

static void put(Out *o, const char *s)
{
	size_t n = strlen(s);
	if (o->len + n + 1 > o->size) { o->ok = false; return; }
	memcpy(o->buf + o->len, s, n + 1);
	o->len += n;
}

// precedencia: 1 suma, 2 producto, 3 unario, 4 potencia, 5 postfijo, 6 primario
static int prec(const Node *n)
{
	switch (n->type) {
	case N_ADD: case N_SUB: return 1;
	case N_MUL: case N_DIV: return 2;
	case N_NEG: return 3;
	case N_POW: return 4;
	case N_FACT: case N_PCT: case N_DEG: return 5;
	case N_NUM: {
		const Num *v = &n->num;
		if (num_sign(v) < 0) return 3;
		if (v->kind == NUM_EXACT && (v->q != 1 || v->pik < 0)) return 2;
		if (v->kind == NUM_EXACT && (v->rad != 1 || v->pik > 0) && v->p != 1) return 2;
		if (v->kind == NUM_COMPLEX) return 1;
		return 6;
	}
	default: return 6;
	}
}

static void pr(Out *o, const Node *n, int min_prec);

static void child(Out *o, const Node *c, int need)
{
	if (prec(c) < need) { put(o, "("); pr(o, c, 0); put(o, ")"); }
	else pr(o, c, need);
}

static void pr(Out *o, const Node *n, int min_prec)
{
	char tmp[96];
	(void)min_prec;
	switch (n->type) {
	case N_NUM:
		fmt_num_store(&n->num, tmp, sizeof tmp);
		put(o, tmp);
		break;
	case N_VAR:
		put(o, n->name);
		break;
	case N_CALL:
		put(o, n->name);
		put(o, "(");
		for (int i = 0; i < n->nk; i++) {
			if (i) put(o, ",");
			pr(o, n->k[i], 0);
		}
		put(o, ")");
		break;
	case N_NEG:
		put(o, "-");
		// "-b*c" se analiza como (-b)*c = -(b*c): no hacen falta paréntesis con * y /
		child(o, n->k[0], 2);   // -(a+b), -b*c, -x^2
		break;
	case N_ADD: case N_SUB:
		child(o, n->k[0], 1);
		put(o, n->type == N_ADD ? "+" : "-");
		child(o, n->k[1], 2);   // a-(b+c)
		break;
	case N_MUL: case N_DIV:
		child(o, n->k[0], 2);
		put(o, n->type == N_MUL ? "*" : "/");
		child(o, n->k[1], 3);   // a/(b*c)
		break;
	case N_POW:
		child(o, n->k[0], 5);   // (-2)^2, (a^b)^c
		put(o, "^");
		child(o, n->k[1], 4);
		break;
	case N_FACT: case N_PCT: case N_DEG:
		child(o, n->k[0], 6);
		put(o, n->type == N_FACT ? "!" : (n->type == N_PCT ? "%" : "\xC2\xB0"));
		break;
	case N_MAT:
		put(o, "[");
		for (int r = 0; r < n->rows; r++) {
			if (r) put(o, ";");
			for (int c = 0; c < n->cols; c++) {
				if (c) put(o, ",");
				pr(o, n->k[r * n->cols + c], 0);
			}
		}
		put(o, "]");
		break;
	}
}

bool ast_print(const Node *n, char *buf, size_t size)
{
	Out o = {buf, size, 0, true};
	if (size) buf[0] = 0;
	pr(&o, n, 0);
	return o.ok;
}
