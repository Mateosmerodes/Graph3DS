// Compilación de un AST a código de pila sobre double, para evaluar miles de
// puntos por fotograma en las gráficas. Usa el mismo analizador y las mismas
// funciones reales (rf_unary/rf_binary) que la calculadora, de modo que la
// semántica coincide; las diferencias son: aritmética en coma flotante
// (no exacta) y sin números complejos (un resultado complejo es NaN = no definido).
#ifndef G3_FEXPR_H
#define G3_FEXPR_H

#include "core/symbols.h"

#define FX_MAX_OPS   1024
#define FX_MAX_STACK 48
#define FX_SLOTS     8     // 0 = x, 1 = y, 2..7 variables ligadas (sum, integ...)

typedef struct {
	uint8_t op;
	uint8_t slot;
	int16_t id;        // BuiltinId
	int32_t len;       // longitud del subprograma (formas especiales)
	double c;
} FxOp;

typedef struct {
	FxOp ops[FX_MAX_OPS];
	int n;
	AngleMode angle;
	bool uses_y;
	long budget;       // evaluaciones de subprogramas restantes (protección)
} FxProg;

// Compila 'src' con variables libres vars[0..nvars-1] (p.ej. {"x"} o {"x","y"}).
// Devuelve E_OK o el error con mensaje.
G3Err fx_compile(FxProg *p, const char *src, int nvars, const char *const *vars,
                 const G3Settings *s, SymTable *st, char *msg, size_t msgn);
G3Err fx_compile_node(FxProg *p, const Node *n, int nvars, const char *const *vars,
                      const G3Settings *s, SymTable *st, Arena *arena, char *msg, size_t msgn);
// Evalúa; NaN si no está definido en ese punto.
double fx_eval(FxProg *p, double x, double y);

#endif
