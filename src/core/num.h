// Número escalar de la calculadora.
//
//   NUM_EXACT   valor exacto  (p/q) · √rad · π^pik   (p/q irreducible, q>0,
//               rad >= 1 libre de cuadrados, |pik| <= G3_PI_POW_MAX)
//   NUM_REAL    aproximación en doble precisión
//   NUM_COMPLEX aproximación compleja en doble precisión (re + im·i)
//
// Las operaciones intentan mantener la forma exacta; si no es posible
// (desbordamiento de int64, formas incompatibles, funciones trascendentes)
// el resultado pasa a NUM_REAL y se considera aproximado.
#ifndef G3_NUM_H
#define G3_NUM_H

#include "core/g3.h"
#include "core/builtins.h"
#include "math/cplx.h"

typedef enum { NUM_EXACT = 0, NUM_REAL, NUM_COMPLEX } NumKind;

typedef struct {
	uint8_t kind;
	int8_t pik;
	int64_t p, q, rad;
	double re, im;
} Num;

Num num_int(int64_t v);
Num num_rat(int64_t p, int64_t q);        // q != 0, se normaliza
Num num_real(double v);
Num num_complex(double re, double im);    // si im == 0 devuelve NUM_REAL
Num num_pi(void);

bool num_is_zero(const Num *a);
bool num_is_exact(const Num *a);
bool num_is_rational(const Num *a);       // exacto sin raíz ni pi
bool num_is_int(const Num *a, int64_t *out); // entero exacto
bool num_is_real(const Num *a);           // exacto o real
double num_to_double(const Num *a);       // parte real
Cx num_to_cx(const Num *a);
int num_sign(const Num *a);               // signo de la parte real

G3Err num_add(const Num *a, const Num *b, Num *out);
G3Err num_sub(const Num *a, const Num *b, Num *out);
G3Err num_mul(const Num *a, const Num *b, Num *out);
G3Err num_div(const Num *a, const Num *b, Num *out);
G3Err num_neg(const Num *a, Num *out);
G3Err num_pow(const Num *a, const Num *b, const G3Settings *s, Num *out);
G3Err num_fact(const Num *a, Num *out);
// x° : convierte grados a la unidad angular activa
G3Err num_degree(const Num *a, const G3Settings *s, Num *out);
// funciones de 1 argumento (sin, ln, sqrt, abs, re, conj...)
G3Err num_func1(BuiltinId id, const Num *a, const G3Settings *s, Num *out);
// funciones de 2 argumentos (log(x,b), root, round, mod, gcd, nCr, polar...)
G3Err num_func2(BuiltinId id, const Num *a, const Num *b, const G3Settings *s, Num *out);
// comparación real (para min/max/ordenación); exacta cuando ambos son racionales
int num_cmp(const Num *a, const Num *b);
// convierte a aproximación (NUM_REAL / NUM_COMPLEX)
Num num_approx(const Num *a);

#endif
