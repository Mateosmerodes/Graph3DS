#ifndef G3_TEST_HELPERS_H
#define G3_TEST_HELPERS_H

#include "core/eval.h"
#include "core/format.h"

extern G3Settings TS;      // ajustes de prueba
extern SymTable TST;       // tabla de símbolos de prueba
extern CalcResult TR;      // último resultado

void th_reset(void);
// ejecuta y devuelve el resultado como texto analizable ("ERR:<código>" si falla)
const char *ev(const char *src);
// valor decimal del resultado (NaN si error o no escalar real)
double evd(const char *src);
G3Err everr(const char *src);
// resultado con formato bonito (√, π) / decimal
const char *evp(const char *src);

#endif
