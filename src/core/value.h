// Valor resultado de una evaluación: escalar, matriz o texto (resultado simbólico).
#ifndef G3_VALUE_H
#define G3_VALUE_H

#include "core/num.h"

typedef struct {
	uint8_t rows, cols;
	Num e[];          // rows*cols elementos, fila a fila
} Matrix;

struct Node;

// Matriz simbólica: cada celda es una expresión en forma normal (AST)
typedef struct {
	uint8_t rows, cols;
	struct Node *e[];
} SMatrix;

typedef enum { VAL_NUM = 0, VAL_MAT, VAL_TEXT, VAL_EXPR, VAL_SMAT } ValKind;

typedef struct {
	uint8_t kind;
	bool sym_approx;
	uint8_t cfmt;         // formato complejo forzado: 0 ninguno, 1 rectangular, 2 polar      // VAL_EXPR/VAL_SMAT con algún coeficiente aproximado
	Num n;
	Matrix *m;            // VAL_MAT (memoria de la arena o del propietario)
	const char *text;     // VAL_TEXT
	struct Node *expr;    // VAL_EXPR (en la arena)
	SMatrix *sm;          // VAL_SMAT (en la arena)
} Value;

static inline Value val_num(Num n) { Value v = {0}; v.kind = VAL_NUM; v.n = n; return v; }
static inline Value val_mat(Matrix *m) { Value v = {0}; v.kind = VAL_MAT; v.m = m; return v; }

Matrix *mat_new(Arena *a, int rows, int cols);    // inicializada a 0 exacto
SMatrix *smat_new(Arena *a, int rows, int cols);  // celdas a NULL
Matrix *mat_clone(Arena *a, const Matrix *m);
size_t mat_bytes(int rows, int cols);
static inline Num *mat_at(Matrix *m, int r, int c) { return &m->e[r * m->cols + c]; }
static inline const Num *mat_cat(const Matrix *m, int r, int c) { return &m->e[r * m->cols + c]; }

// Formatea un valor en una línea: [1,2;3,4] para matrices
void fmt_value(const Value *v, const G3Settings *s, bool pretty, bool prefer_exact, char *buf, size_t n);
// ¿todos los componentes son exactos?
bool value_is_exact(const Value *v);

#endif
