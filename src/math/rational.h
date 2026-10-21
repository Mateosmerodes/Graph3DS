// Aritmética racional exacta sobre int64 con detección de desbordamiento.
// Todas las funciones devuelven true si el resultado es exacto y representable;
// false si hay desbordamiento (el llamador debe pasar a punto flotante).
#ifndef G3_RATIONAL_H
#define G3_RATIONAL_H

#include <stdint.h>
#include <stdbool.h>

typedef struct { int64_t p, q; } Rat;   // q > 0, gcd(|p|,q) = 1

int64_t rat_gcd(int64_t a, int64_t b);           // gcd(|a|,|b|), gcd(0,0)=0
bool rat_make(int64_t p, int64_t q, Rat *out);   // normaliza; q != 0
bool rat_add(Rat a, Rat b, Rat *out);
bool rat_sub(Rat a, Rat b, Rat *out);
bool rat_mul(Rat a, Rat b, Rat *out);
bool rat_div(Rat a, Rat b, Rat *out);            // b != 0
bool rat_pow(Rat a, int64_t n, Rat *out);         // a^n; a=0,n<0 -> false
int rat_cmp(Rat a, Rat b);                       // -1,0,1 (sin desbordamiento)
double rat_to_double(Rat a);
bool rat_is_int(Rat a);

bool i64_mul(int64_t a, int64_t b, int64_t *out);
bool i64_add(int64_t a, int64_t b, int64_t *out);
bool i64_pow(int64_t a, int64_t n, int64_t *out); // n >= 0
// raíz entera exacta: true si n = r^k con r entero (n>=0 o k impar)
bool i64_iroot(int64_t n, int k, int64_t *r);
// Separa n>0 en n = c^2 * s con s libre de cuadrados (s <= n).
// Devuelve false si n es demasiado grande para factorizar con seguridad.
bool i64_sqfree(int64_t n, int64_t *c, int64_t *s);

// Aproxima x por una fracción p/q con |q| <= maxden (fracciones continuas).
// Solo para conversión explícita decimal->fracción solicitada por el usuario.
bool rat_from_double(double x, int64_t maxden, double tol, Rat *out);

#endif
