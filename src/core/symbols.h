// Tabla de símbolos del usuario: variables y funciones.
// Las variables guardan el VALOR (se evalúan al asignarse, como en una calculadora).
// Las funciones guardan el texto del cuerpo y su AST analizado.
#ifndef G3_SYMBOLS_H
#define G3_SYMBOLS_H

#include "core/value.h"
#include "parser/parser.h"

typedef struct {
	char name[G3_NAME_MAX];
	Value v;            // si v.kind == VAL_MAT, v.m apunta a memoria propia (malloc)
	bool used;
} UVar;

typedef struct {
	char name[G3_NAME_MAX];
	int np;
	char params[G3_MAX_PARAMS][G3_NAME_MAX];
	char body_src[G3_EXPR_MAX + 1];
	Node *body;         // AST en 'mem'
	void *mem;          // bloque propio (malloc) con la arena del AST
	bool used;
} UFunc;

typedef struct {
	UVar vars[G3_MAX_VARS];
	UFunc funcs[G3_MAX_FUNCS];
	UVar ans;           // último resultado (Ans)
	bool has_ans;
	bool dirty;         // hay cambios sin guardar
} SymTable;

void symtab_init(SymTable *st);
void symtab_free(SymTable *st);           // libera toda la memoria propia
void symtab_clear(SymTable *st);          // borra todo

G3Err symtab_set_var(SymTable *st, const char *name, const Value *v);
const Value *symtab_get_var(const SymTable *st, const char *name);
G3Err symtab_set_ans(SymTable *st, const Value *v);
// define o redefine f(params) = body. Detecta referencias circulares.
G3Err symtab_def_func(SymTable *st, const char *name, int np, const char (*params)[G3_NAME_MAX],
                      const char *body_src, char *msg, size_t msgn);
const UFunc *symtab_get_func(const SymTable *st, const char *name);
bool symtab_delete(SymTable *st, const char *name);
bool symtab_is_known(void *st, const char *name);   // para ParseEnv.is_known
int symtab_count_vars(const SymTable *st);
int symtab_count_funcs(const SymTable *st);

#endif
