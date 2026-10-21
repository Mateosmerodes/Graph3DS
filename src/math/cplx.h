// Números complejos en doble precisión.
// Ramas principales: arg(z) en (-pi, pi]; log, sqrt y pow usan esa rama.
#ifndef G3_CPLX_H
#define G3_CPLX_H

#include "core/g3.h"

typedef struct { double re, im; } Cx;

static inline Cx cx(double re, double im) { Cx z = {re, im}; return z; }
Cx cx_add(Cx a, Cx b);
Cx cx_sub(Cx a, Cx b);
Cx cx_mul(Cx a, Cx b);
bool cx_div(Cx a, Cx b, Cx *out);   // false si b == 0
double cx_abs(Cx a);                // módulo (hypot, sin desbordamiento intermedio)
double cx_arg(Cx a);                // argumento principal; arg(0) = 0
Cx cx_conj(Cx a);
Cx cx_exp(Cx a);
bool cx_log(Cx a, Cx *out);         // false si a == 0
Cx cx_sqrt(Cx a);
bool cx_pow(Cx a, Cx b, Cx *out);   // 0^w con Re(w)<=0 -> false
Cx cx_powi(Cx a, long n);           // potencia entera exacta por cuadrados (n>=0)
Cx cx_sin(Cx a);
Cx cx_cos(Cx a);
bool cx_tan(Cx a, Cx *out);
Cx cx_sinh(Cx a);
Cx cx_cosh(Cx a);
bool cx_tanh(Cx a, Cx *out);
bool cx_asin(Cx a, Cx *out);
bool cx_acos(Cx a, Cx *out);
bool cx_atan(Cx a, Cx *out);        // singularidades en +-i
bool cx_asinh(Cx a, Cx *out);
bool cx_acosh(Cx a, Cx *out);
bool cx_atanh(Cx a, Cx *out);       // singularidades en +-1
Cx cx_polar(double r, double theta);

#endif
