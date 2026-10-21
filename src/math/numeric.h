// Métodos numéricos sobre funciones reales f(x).
#ifndef G3_NUMERIC_H
#define G3_NUMERIC_H

#include "core/g3.h"

// f devuelve el valor (NaN si no está definido). Un error "duro" (límite de
// trabajo, error de tipo) se comunica poniendo *err != E_OK: el método aborta.
typedef double (*RealFn)(void *ud, double x, G3Err *err);

enum {
	NR_LOW_PRECISION = 1,   // error estimado mayor que la tolerancia pedida
	NR_SUSPECT_POLE  = 2,   // el "cero" encontrado parece una discontinuidad
	NR_MAXITER       = 4,
};

typedef struct {
	double value;
	double error;      // estimación del error absoluto
	int evals;         // evaluaciones de f
	int iters;
	unsigned flags;
	const char *method;
	const char *why;   // motivo en caso de fallo
} NumResult;

// Derivada por extrapolación de Richardson (Ridders) con estimación de error.
// Comprueba que las derivadas laterales coinciden (detecta puntos no derivables).
G3Err nd_derivative(RealFn f, void *ud, double x, NumResult *r);

// Integral definida en [a,b] finito: cuadratura adaptativa Gauss-Kronrod 7-15.
// tol: tolerancia absoluta/relativa; maxsub: subintervalos máximos.
G3Err nd_integrate(RealFn f, void *ud, double a, double b, double tol, int maxsub, NumResult *r);

// Bisección en [a,b] (requiere cambio de signo).
G3Err nd_bisect(RealFn f, void *ud, double a, double b, double tol, int maxit, NumResult *r);

// Newton-Raphson desde x0 con derivada numérica.
G3Err nd_newton(RealFn f, void *ud, double x0, double tol, int maxit, NumResult *r);

// Busca raíces en [a,b]: muestreo en n subintervalos, bisección en cada cambio
// de signo y Newton para raíces de multiplicidad par. Descarta polos.
// Devuelve el número de raíces (<= maxroots); *flags informa de incidencias.
int nd_find_roots(RealFn f, void *ud, double a, double b, int n, double tol, int maxit,
                  double *roots, int maxroots, unsigned *flags, G3Err *err);

#endif
