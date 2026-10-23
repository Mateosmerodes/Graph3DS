// Operaciones simbólicas sobre valores (escalares VAL_EXPR y matrices VAL_SMAT).
// Todas pasan por la forma normal de math/poly: el resultado está expandido y
// agrupado; si resulta constante vuelve a ser numérico (VAL_NUM / VAL_MAT).
//
// Operaciones de matrices simbólicas admitidas (n <= 6, con los límites de poly):
//   +, -, *, k·A, A/k, trans, trace, det (desarrollo por cofactores),
//   inv (adjunta / det), A^n (|n| <= 32), charpoly (det(A - lambda·I)).
// No admitidas en simbólico (E_TYPE con mensaje): rref, rank, linsolve, norm.
#ifndef G3_SYMVAL_H
#define G3_SYMVAL_H

#include "core/value.h"
#include "core/builtins.h"
#include "parser/ast.h"

#define SYM_MAT_MAX 6

typedef struct {
	Arena *a;
	const G3Settings *s;
	char msg[96];
} SymEnv;

// ¿el valor es simbólico (o una operación con él lo será)?
static inline bool val_is_sym(const Value *v) { return v->kind == VAL_EXPR || v->kind == VAL_SMAT; }

// Variable libre como valor simbólico
G3Err sym_symbol(SymEnv *e, const char *name, Value *out);
// a op b con op en N_ADD, N_SUB, N_MUL, N_DIV, N_POW (al menos uno simbólico)
G3Err sym_binop(SymEnv *e, int op, const Value *a, const Value *b, Value *out);
G3Err sym_neg(SymEnv *e, const Value *a, Value *out);
// función escalar predefinida con argumentos simbólicos -> expresión
G3Err sym_call(SymEnv *e, BuiltinId id, const char *name, const Value *args, int nargs, Value *out);
// matriz literal con alguna celda simbólica
G3Err sym_matrix(SymEnv *e, int rows, int cols, const Value *cells, Value *out);
// det, inv, trans, trace sobre VAL_SMAT (o VAL_MAT para charpoly)
G3Err sym_matfunc(SymEnv *e, BuiltinId id, const Value *a, Value *out);
// polinomio característico det(A - lambda·I) de una matriz numérica o simbólica
G3Err sym_charpoly(SymEnv *e, const Value *a, Value *out);
// sustituye y normaliza: convierte un AST en valor (NUM si es constante)
G3Err sym_from_node(SymEnv *e, const Node *n, Value *out);

#endif
