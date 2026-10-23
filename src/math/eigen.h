// Valores y vectores propios de matrices numéricas (hasta G3_MAT_MAX).
//
//  1. Polinomio característico p(λ) = det(λI - A) por Faddeev-LeVerrier con
//     aritmética Num (exacto si las entradas son exactas).
//  2. Raíces exactas: λ = 0, raíces racionales (teorema de la raíz racional, con
//     multiplicidad) y el factor cuadrático restante (con √ o complejos).
//  3. Si queda grado >= 3: método de Aberth (complejo, double) + Newton.
//     Esas raíces se marcan como aproximadas.
//  4. Vectores propios de valores reales: núcleo exacto de (A - λI) si λ es exacto;
//     iteración inversa si es aproximado. Se verifica ||A v - λ v|| / ||v||.
//  Los vectores propios de valores complejos no se calculan (no hay matrices
//  complejas); se indica en la nota.
#ifndef G3_EIGEN_H
#define G3_EIGEN_H

#include "core/value.h"
#include "math/cplx.h"

#define EIG_MAX G3_MAT_MAX

// Valor: real = re + re2 (re2 = parte radical exacta de una raíz cuadrática, p.ej.
// 1 + √2, o 0); complejo = re ± im·i.
typedef struct {
	Num re, re2, im;
	bool complex;
	bool exact;
	int mult;            // multiplicidad algebraica
	int nvec;            // vectores propios calculados (multiplicidad geométrica si exacto)
	Num vec[EIG_MAX][EIG_MAX];
	double residual;     // máx. ||A v - λ v|| / ||v|| de sus vectores
} EigVal;

typedef struct {
	int n;               // tamaño de la matriz
	Num poly[EIG_MAX + 1];  // p(λ) = Σ poly[k] λ^k (mónico)
	bool poly_exact;
	int count;           // valores propios distintos
	EigVal v[EIG_MAX];
	bool any_numeric;
	char note[128];
} EigenResult;

G3Err eigen_compute(Arena *a, const G3Settings *s, const Matrix *A, EigenResult *out, char *msg, size_t msgn);

// Raíces de un polinomio de coeficientes Num (grado <= EIG_MAX), mismo método.
// Usado también por el resolvedor de polinomios.
typedef struct {
	int count;
	struct {
		Num re, re2, im;       // como en EigVal
		bool complex, exact;
		int mult;
		double residual;       // |p(r)| / (suma |coef|·|r|^k): verificación por sustitución
	} r[EIG_MAX];
	bool any_numeric;
	char method[96];
} PolyRoots;
// texto de una raíz: "a", "a+b" (b radical), "a±bi"
void fmt_root(const Num *re, const Num *re2, const Num *im, bool complex, const G3Settings *s,
              bool pretty, char *buf, size_t n);
// valor aproximado de una raíz (re + re2, im)
Cx root_value(const Num *re, const Num *re2, const Num *im, bool complex);
G3Err poly_roots_num(const Num *coef, int deg, const G3Settings *s, PolyRoots *out);

#endif
