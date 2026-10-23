// Evaluador del AST. Independiente de la interfaz.
#ifndef G3_EVAL_H
#define G3_EVAL_H

#include "core/symbols.h"
#include "math/numeric.h"

#define G3_MAX_LOCALS 24

typedef struct {
	const G3Settings *set;
	SymTable *st;
	Arena *arena;          // memoria temporal de esta evaluación (matrices, AST derivados)
	int depth;
	long steps, max_steps;
	G3Err err;
	char msg[96];
	int nloc;
	int loc_base;          // primer local visible (ámbito de la función actual)
	struct { const char *name; Value v; } loc[G3_MAX_LOCALS];
	// información del último método numérico usado (para mostrarla)
	NumResult last_num;
	bool used_numeric;
	bool symbolic;         // los nombres no definidos se tratan como símbolos libres
} EvalCtx;

void eval_init(EvalCtx *c, const G3Settings *s, SymTable *st, Arena *arena);
Value eval_node(EvalCtx *c, const Node *n);
// Error con mensaje (solo registra el primero)
void eval_fail(EvalCtx *c, G3Err e, const char *fmt, ...);

// Evalúa expr como función real de la variable 'var' (para métodos numéricos)
typedef struct { EvalCtx *c; const Node *expr; const char *var; } RealClosure;
double eval_real_closure(void *ud, double x, G3Err *err);

// Inserta (copia) el cuerpo de las funciones de usuario en el árbol
Node *eval_inline_user(EvalCtx *c, const Node *n, int depth);

// ---- ejecución de una línea de la calculadora ----
typedef struct {
	StmtKind kind;
	char name[G3_NAME_MAX];
	Value v;              // resultado (en la arena)
	G3Err err;
	char msg[96];
	bool exact;           // todos los componentes del resultado son exactos
	bool numeric;         // se usó un método numérico (resultado aproximado)
	NumResult num;        // datos del método numérico
} CalcResult;

// Analiza y ejecuta: expresión, asignación "a = ...", definición "f(x) = ...".
// Las ecuaciones "a = b" con lado izquierdo no asignable devuelven E_SYNTAX
// (se resuelven en el módulo de ecuaciones).
void calc_execute(const char *src, const G3Settings *s, SymTable *st, Arena *arena, CalcResult *out);

#endif
