// Resolución de ecuaciones en una variable.
//  1) Si lhs - rhs es un polinomio de grado <= 2 con coeficientes reales, se
//     resuelve de forma EXACTA (lineal / fórmula cuadrática, raíces complejas
//     incluidas). Grado 3-4, o coeficientes complejos: raíces racionales exactas +
//     cuadrática exacta + Aberth numérico (math/eigen: poly_roots_num), verificadas
//     por sustitución y con multiplicidades.
//  2) Si no, búsqueda NUMÉRICA de raíces en [a,b]: muestreo + bisección +
//     pulido con Newton. Las soluciones se marcan como aproximadas.
#ifndef G3_EQUATION_H
#define G3_EQUATION_H

#include "core/eval.h"

#define EQ_MAX_ROOTS 12

typedef struct {
	Num re, im;        // im = 0 exacto si la raíz es real
	Num re2;           // parte radical exacta (raíz = re + re2), 0 si no hay
	bool complex;
	bool exact;
	int mult;          // multiplicidad (1 si simple)
	double residual;   // verificación por sustitución (relativa)
} EqRoot;

typedef enum { EQ_SOLVED, EQ_NO_SOLUTION, EQ_ALL_X, EQ_NONE_FOUND } EqStatus;

typedef struct {
	EqStatus status;
	int degree;        // grado del polinomio o -1 si no es polinómica
	int nroots;
	EqRoot roots[EQ_MAX_ROOTS];
	char method[96];
	char note[96];
	Num coef[5];       // coeficientes c0 + c1 x + ... + c4 x^4 (si es polinómica)
} EqSolution;

// Resuelve lhs = rhs (rhs puede ser NULL: lhs = 0) en la variable 'var'.
// [a,b]: intervalo para la búsqueda numérica.
G3Err eq_solve(EvalCtx *c, const Node *lhs, const Node *rhs, const char *var,
               double a, double b, EqSolution *out);

// Versión de texto: analiza "expr = expr" (o "expr", igualado a 0).
G3Err eq_solve_text(const char *src, const char *var, double a, double b,
                    const G3Settings *s, SymTable *st, Arena *arena, EqSolution *out,
                    char *msg, size_t msgn);

// Extrae coeficientes polinómicos (grado <= maxdeg). false si no es polinómica.
bool eq_poly(EvalCtx *c, const Node *n, const char *var, Num *coef, int maxdeg, int *deg);

#endif
