// Formateo de números para pantalla y para almacenamiento.
#ifndef G3_FORMAT_H
#define G3_FORMAT_H

#include "core/num.h"

// Decimal con 'digits' cifras significativas; notación científica (1.5E-7)
// si |v| >= 1e10 o |v| < 1e-6. El texto se puede volver a analizar.
void fmt_double(double v, int digits, char *buf, size_t n);

// Forma exacta. pretty=true usa los glifos √ y π; false usa sqrt() y pi
// (siempre analizable). Requiere a->kind == NUM_EXACT.
void fmt_exact(const Num *a, bool pretty, char *buf, size_t n);

// Número completo: exacto si prefer_exact y es exacto; si no, decimal.
// Complejos en forma rectangular (a+bi) o polar (r·e^(iθ)) según s->cfmt.
void fmt_num(const Num *a, const G3Settings *s, bool pretty, bool prefer_exact, char *buf, size_t n);

// Texto que, al analizarse, reproduce exactamente el valor (persistencia)
void fmt_num_store(const Num *a, char *buf, size_t n);

#endif
