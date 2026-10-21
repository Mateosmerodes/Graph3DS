// Derivación simbólica limitada y simplificación algebraica básica.
// Cubre: polinomios, potencias, productos, cocientes, exp, ln, log, raíces,
// funciones trigonométricas, hiperbólicas y sus inversas, abs (como sign(u)·u').
// NO es un sistema de álgebra computacional general: no factoriza ni expande.
#ifndef G3_SYMDIFF_H
#define G3_SYMDIFF_H

#include "parser/ast.h"

// Devuelve d(n)/d(var) simplificada, o NULL con *err/msg si no es posible.
Node *sym_diff(Arena *a, const Node *n, const char *var, const G3Settings *s, G3Err *err, char *msg, size_t msgn);
// Simplificación local (plegado de constantes exactas, neutros, signos).
Node *sym_simplify(Arena *a, Node *n, const G3Settings *s);

#endif
