#include "core/symbols.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

void symtab_init(SymTable *st)
{
	memset(st, 0, sizeof *st);
}

static void var_release(UVar *v)
{
	if (v->v.kind == VAL_MAT && v->v.m) free(v->v.m);
	memset(v, 0, sizeof *v);
}

static void func_release(UFunc *f)
{
	free(f->mem);
	memset(f, 0, sizeof *f);
}

void symtab_free(SymTable *st)
{
	for (int i = 0; i < G3_MAX_VARS; i++) if (st->vars[i].used) var_release(&st->vars[i]);
	for (int i = 0; i < G3_MAX_FUNCS; i++) if (st->funcs[i].used) func_release(&st->funcs[i]);
	if (st->has_ans) var_release(&st->ans);
	st->has_ans = false;
}

void symtab_clear(SymTable *st)
{
	symtab_free(st);
	symtab_init(st);
	st->dirty = true;
}

static G3Err copy_value(UVar *dst, const char *name, const Value *v)
{
	if (v->kind == VAL_TEXT) return E_TYPE;
	Value nv = *v;
	if (v->kind == VAL_MAT) {
		size_t sz = mat_bytes(v->m->rows, v->m->cols);
		Matrix *m = (Matrix *)malloc(sz);
		if (!m) return E_MEMORY;
		memcpy(m, v->m, sz);
		nv.m = m;
	}
	var_release(dst);
	g3_strlcpy(dst->name, name, sizeof dst->name);
	dst->v = nv;
	dst->used = true;
	return E_OK;
}

static UVar *find_var(SymTable *st, const char *name)
{
	for (int i = 0; i < G3_MAX_VARS; i++)
		if (st->vars[i].used && !strcmp(st->vars[i].name, name)) return &st->vars[i];
	return NULL;
}

static UFunc *find_func(SymTable *st, const char *name)
{
	for (int i = 0; i < G3_MAX_FUNCS; i++)
		if (st->funcs[i].used && !strcmp(st->funcs[i].name, name)) return &st->funcs[i];
	return NULL;
}

G3Err symtab_set_var(SymTable *st, const char *name, const Value *v)
{
	if (!is_valid_name(name) || name_reserved(name)) return E_NAME;
	UFunc *f = find_func(st, name);
	if (f) func_release(f);   // un nombre no puede ser a la vez función y variable
	UVar *slot = find_var(st, name);
	if (!slot) {
		for (int i = 0; i < G3_MAX_VARS && !slot; i++)
			if (!st->vars[i].used) slot = &st->vars[i];
	}
	if (!slot) return E_LIMIT;
	st->dirty = true;
	return copy_value(slot, name, v);
}

const Value *symtab_get_var(const SymTable *st, const char *name)
{
	if (!strcmp(name, "Ans")) return st->has_ans ? &st->ans.v : NULL;
	UVar *v = find_var((SymTable *)st, name);
	return v ? &v->v : NULL;
}

G3Err symtab_set_ans(SymTable *st, const Value *v)
{
	if (v->kind == VAL_TEXT) return E_OK;
	G3Err e = copy_value(&st->ans, "Ans", v);
	if (!e) st->has_ans = true;
	return e;
}

const UFunc *symtab_get_func(const SymTable *st, const char *name)
{
	return find_func((SymTable *)st, name);
}

bool symtab_is_known(void *ud, const char *name)
{
	SymTable *st = (SymTable *)ud;
	return find_var(st, name) || find_func(st, name);
}

// ¿la función 'from' alcanza (llama, directa o indirectamente) a 'target'?
static bool reaches(SymTable *st, const Node *n, const char *target, int depth)
{
	if (!n || depth > 32) return depth > 32;
	if ((n->type == N_CALL && n->bid == BI_NONE) || (n->type == N_VAR && n->bid < 0)) {
		if (!strcmp(n->name, target)) return true;
		UFunc *g = find_func(st, n->name);
		if (g && reaches(st, g->body, target, depth + 1)) return true;
	}
	for (int i = 0; i < n->nk; i++)
		if (reaches(st, n->k[i], target, depth)) return true;
	return false;
}

G3Err symtab_def_func(SymTable *st, const char *name, int np, const char (*params)[G3_NAME_MAX],
                      const char *body_src, char *msg, size_t msgn)
{
	if (!is_valid_name(name) || name_reserved(name)) { snprintf(msg, msgn, "Nombre no valido"); return E_NAME; }
	// np == 0: definición diferida (A := expr)
	if (np < 0 || np > G3_MAX_PARAMS) { snprintf(msg, msgn, "Entre 0 y %d parametros", G3_MAX_PARAMS); return E_ARGS; }
	if (strlen(body_src) > G3_EXPR_MAX) { snprintf(msg, msgn, "Cuerpo demasiado largo"); return E_LIMIT; }

	ParseEnv env = {0};
	env.is_known = symtab_is_known;
	env.ud = st;
	env.nlocals = np;
	for (int i = 0; i < np; i++) env.locals[i] = params[i];

	// 1) análisis en una arena temporal para medir la memoria necesaria
	static uint8_t scratch[96 * 1024];
	Arena tmp;
	arena_init(&tmp, scratch, sizeof scratch);
	ParseResult pr;
	Node *body = parse_expr(body_src, &env, &tmp, &pr);
	if (!body) { snprintf(msg, msgn, "%s", pr.msg); return pr.err ? pr.err : E_SYNTAX; }
	// 2) referencias circulares: el cuerpo no puede llegar a llamarse a sí mismo
	if (reaches(st, body, name, 0)) { snprintf(msg, msgn, "Referencia circular"); return E_RECURSION; }

	// 3) copia definitiva en un bloque propio del tamaño justo
	size_t need = tmp.used + 64;
	void *mem = malloc(need);
	if (!mem) { snprintf(msg, msgn, "Sin memoria"); return E_MEMORY; }
	Arena own;
	arena_init(&own, mem, need);
	body = parse_expr(body_src, &env, &own, &pr);
	if (!body) { free(mem); snprintf(msg, msgn, "%s", pr.msg); return pr.err ? pr.err : E_MEMORY; }

	UVar *v = find_var(st, name);
	if (v) var_release(v);
	UFunc *f = find_func(st, name);
	if (!f) {
		for (int i = 0; i < G3_MAX_FUNCS && !f; i++)
			if (!st->funcs[i].used) f = &st->funcs[i];
	}
	if (!f) { free(mem); snprintf(msg, msgn, "Demasiadas funciones"); return E_LIMIT; }
	func_release(f);
	g3_strlcpy(f->name, name, sizeof f->name);
	f->np = np;
	for (int i = 0; i < np; i++) g3_strlcpy(f->params[i], params[i], G3_NAME_MAX);
	g3_strlcpy(f->body_src, body_src, sizeof f->body_src);
	f->body = body;
	f->mem = mem;
	f->used = true;
	st->dirty = true;
	if (msg && msgn) msg[0] = 0;
	return E_OK;
}

bool symtab_delete(SymTable *st, const char *name)
{
	UVar *v = find_var(st, name);
	if (v) { var_release(v); st->dirty = true; return true; }
	UFunc *f = find_func(st, name);
	if (f) { func_release(f); st->dirty = true; return true; }
	return false;
}

int symtab_count_vars(const SymTable *st)
{
	int n = 0;
	for (int i = 0; i < G3_MAX_VARS; i++) n += st->vars[i].used;
	return n;
}

int symtab_count_funcs(const SymTable *st)
{
	int n = 0;
	for (int i = 0; i < G3_MAX_FUNCS; i++) n += st->funcs[i].used;
	return n;
}
