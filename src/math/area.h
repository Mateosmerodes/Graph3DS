// Áreas entre dos funciones (o entre una función y el eje x) en [a,b]:
// intersecciones, integral con signo ∫(f-g) y área geométrica ∫|f-g|.
// Independiente de la interfaz; usa los métodos de math/numeric.
#ifndef G3_AREA_H
#define G3_AREA_H

#include "math/numeric.h"

#define AREA_MAX_X 32           // intersecciones como máximo
#define AREA_EVAL_BUDGET 120000 // evaluaciones máximas de un cálculo

enum {
	AREA_LOW_PREC = 1,          // algún tramo no alcanzó la tolerancia (resultado marcado)
	AREA_MANY_X   = 2,          // demasiadas intersecciones (se usan las primeras)
	AREA_POLE     = 4,          // cambio de signo por un polo (no es intersección)
	AREA_EQUAL    = 8,          // f = g en una parte del intervalo (infinitos puntos comunes)
};

typedef struct {
	double a, b;                // límites usados (a < b)
	int nx;                     // intersecciones dentro de [a,b], ordenadas
	double xs[AREA_MAX_X];
	double integral;            // ∫(f-g) dx en [a,b]
	double area;                // ∫|f-g| dx en [a,b]
	double err;                 // estimación del error absoluto (suma de tramos)
	int pieces;                 // tramos integrados (separados en las intersecciones)
	int evals;
	unsigned flags;             // AREA_*
	const char *why;            // motivo si falla
} AreaResult;

// RealFn sobre un FxProg de una variable (fx_eval)
double area_fx(void *prog, double x, G3Err *err);

// Intersecciones de f y g en [a,b] (g == NULL: el eje x), ordenadas y sin repetir.
int area_intersections(RealFn f, void *uf, RealFn g, void *ug, double a, double b,
                       double *xs, int max, unsigned *flags, G3Err *err);

// Integral con signo y área geométrica entre f y g (g == NULL: el eje x) en [a,b].
// Si a > b se intercambian (el área no depende del orden; la integral sí: se devuelve
// la de a a b con el signo correspondiente).
G3Err area_between(RealFn f, void *uf, RealFn g, void *ug, double a, double b, double tol, AreaResult *r);

#endif
