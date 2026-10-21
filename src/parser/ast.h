// Árbol sintáctico abstracto de expresiones.
#ifndef G3_AST_H
#define G3_AST_H

#include "core/g3.h"
#include "core/num.h"

typedef enum {
	N_NUM,     // literal numérico (num)
	N_VAR,     // identificador (name); bid = ConstId si es constante predefinida
	N_CALL,    // llamada name(k[0..nk-1]); bid = BuiltinId o BI_NONE (usuario)
	N_NEG,     // -k0
	N_ADD, N_SUB, N_MUL, N_DIV, N_POW,  // k0 op k1
	N_FACT,    // k0!
	N_PCT,     // k0%   (= k0/100)
	N_DEG,     // k0°   (grados -> unidad angular activa)
	N_MAT,     // matriz literal rows x cols, k en orden fila a fila
} NodeType;

typedef struct Node {
	uint8_t type;
	uint8_t nk;
	uint8_t rows, cols;
	int16_t bid;
	char name[G3_NAME_MAX];
	Num num;
	struct Node **k;
} Node;

Node *ast_new(Arena *a, NodeType t, int nk);
Node *ast_num(Arena *a, Num v);
Node *ast_var(Arena *a, const char *name);
Node *ast_bin(Arena *a, NodeType t, Node *l, Node *r);
Node *ast_un(Arena *a, NodeType t, Node *x);
Node *ast_clone(Arena *a, const Node *n);
// sustituye cada variable params[i] por args[i] (copiando el árbol)
Node *ast_subst(Arena *a, const Node *n, int np, const char (*params)[G3_NAME_MAX], Node *const *args);
int ast_count(const Node *n);
// true si el árbol menciona la variable/función name
bool ast_uses(const Node *n, const char *name);

// Imprime el árbol como texto analizable de nuevo (paréntesis mínimos).
// Devuelve false si el búfer es insuficiente.
bool ast_print(const Node *n, char *buf, size_t size);

#endif
