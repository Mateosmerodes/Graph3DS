// Operaciones con matrices y vectores (vector = matriz 1xn o nx1).
// Los elementos son Num: si todos son exactos, la eliminación gaussiana es
// exacta (fracciones); si aparece un desbordamiento pasa a aproximación.
// Las matrices complejas no están soportadas (E_TYPE).
#ifndef G3_MATRIX_H
#define G3_MATRIX_H

#include "core/value.h"

G3Err mat_add(Arena *a, const Matrix *x, const Matrix *y, bool sub, Matrix **out);
G3Err mat_mul(Arena *a, const Matrix *x, const Matrix *y, Matrix **out);
G3Err mat_scale(Arena *a, const Matrix *x, const Num *k, bool divide, Matrix **out);
G3Err mat_neg(Arena *a, const Matrix *x, Matrix **out);
G3Err mat_transpose(Arena *a, const Matrix *x, Matrix **out);
G3Err mat_det(Arena *a, const Matrix *x, Num *out);
G3Err mat_inverse(Arena *a, const Matrix *x, Matrix **out);
G3Err mat_powi(Arena *a, const Matrix *x, int64_t n, Matrix **out);
G3Err mat_identity(Arena *a, int n, Matrix **out);
// resuelve A x = b (A cuadrada, b columna o fila de longitud n)
G3Err mat_solve(Arena *a, const Matrix *A, const Matrix *b, Matrix **out);
G3Err mat_rref(Arena *a, const Matrix *x, Matrix **out, int *rank);
G3Err mat_trace(const Matrix *x, Num *out);
// vectores
int vec_len(const Matrix *v);   // n si es 1xn o nx1, -1 si no es vector
G3Err vec_dot(const Matrix *u, const Matrix *v, Num *out);
G3Err vec_cross(Arena *a, const Matrix *u, const Matrix *v, Matrix **out);
G3Err vec_norm(const Matrix *v, const G3Settings *s, Num *out);   // euclídea (Frobenius en matrices)

#endif
