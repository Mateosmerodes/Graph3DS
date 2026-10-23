// Tabla de funciones y constantes predefinidas (compartida por el analizador,
// el evaluador exacto y el compilador rápido para gráficas).
#ifndef G3_BUILTINS_H
#define G3_BUILTINS_H

#include "core/g3.h"

typedef enum {
	BI_NONE = -1,
	// --- reales/complejas de 1 argumento (compilables para gráficas) ---
	BI_SIN, BI_COS, BI_TAN, BI_ASIN, BI_ACOS, BI_ATAN,
	BI_SINH, BI_COSH, BI_TANH, BI_ASINH, BI_ACOSH, BI_ATANH,
	BI_LN, BI_LOG, BI_EXP, BI_SQRT, BI_CBRT, BI_ABS,
	BI_FLOOR, BI_CEIL, BI_SIGN, BI_RAD, BI_DEG, BI_GAMMA, BI_FACT,
	BI_SEC, BI_CSC, BI_COT,
	// --- varios argumentos ---
	BI_ROOT, BI_ROUND, BI_MOD, BI_GCD, BI_LCM, BI_NCR, BI_NPR, BI_MIN, BI_MAX, BI_ATAN2,
	// --- complejos ---
	BI_RE, BI_IM, BI_CONJ, BI_ARG, BI_POLAR, BI_TOPOLAR, BI_TORECT,
	// --- matrices y vectores ---
	BI_DET, BI_INV, BI_TRANS, BI_IDENT, BI_DOT, BI_CROSS, BI_NORM, BI_LINSOLVE,
	BI_RREF, BI_RANK, BI_TRACE, BI_ZEROS,
	BI_CHARPOLY, BI_EIGVALS, BI_UNIT, BI_ANGLE,
	// --- formas especiales (reciben la expresión sin evaluar) ---
	BI_DERIV, BI_INTEG, BI_SOLVE, BI_BISECT, BI_SUM, BI_PROD, BI_DIFF,
	BI_GRAD, BI_DIV, BI_ROT,
	// --- conversión de presentación ---
	BI_FRAC, BI_APPROX,
	BI_COUNT
} BuiltinId;

enum {
	BF_SPECIAL = 1,   // forma especial: argumentos no evaluados
	BF_COMPILE = 2,   // admitida en el compilador rápido de gráficas
	BF_MATRIX  = 4,   // opera con matrices
};

typedef struct {
	const char *name;
	BuiltinId id;
	int8_t min_args, max_args;
	uint8_t flags;
	const char *help;  // firma breve para la ayuda/teclado
} BuiltinInfo;

const BuiltinInfo *builtin_find(const char *name);
const BuiltinInfo *builtin_get(BuiltinId id);

typedef enum { CONST_NONE = -1, CONST_PI, CONST_E, CONST_I } ConstId;
ConstId const_find(const char *name);

// true si el nombre está reservado (función, constante o palabra clave)
bool name_reserved(const char *name);

// ---- funciones reales compartidas ----
// Devuelven NaN y ponen *err (si no es NULL) en caso de error de dominio.
double rf_unary(BuiltinId id, double x, AngleMode ang, G3Err *err);
double rf_binary(BuiltinId id, double a, double b, AngleMode ang, G3Err *err);
double rf_fact(double n, G3Err *err);
double rf_pow(double a, double b, G3Err *err);

#endif
