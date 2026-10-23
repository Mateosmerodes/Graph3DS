// Graph3DS - definiciones comunes del motor matemático.
// Este módulo y todo src/core, src/parser, src/math, src/graph2d/plot2d,
// src/graph3d/surface y src/storage son C11 puro: no dependen de libctru.
#ifndef G3_H
#define G3_H

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

// ---- Límites configurables (seguros para la 3DS: 64 MB de RAM de aplicación) ----
#define G3_EXPR_MAX        256    // longitud máxima de una expresión (bytes UTF-8)
#define G3_NAME_MAX        16     // longitud máxima de un identificador (incluye '\0')
#define G3_MAX_NODES       1024   // nodos AST por análisis
#define G3_MAX_PARAMS      4      // parámetros de una función de usuario
#define G3_MAX_DEPTH       64     // profundidad de recursión de evaluación
#define G3_MAX_STEPS       2000000L // pasos de evaluación por cálculo (corta bucles caros)
#define G3_MAT_MAX         8      // dimensión máxima de matrices (filas y columnas)
#define G3_MAX_VARS        64
#define G3_MAX_FUNCS       32
#define G3_PI_POW_MAX      4      // |k| máximo en forma exacta q·√s·π^k

typedef enum {
	E_OK = 0,
	E_SYNTAX,      // error de sintaxis
	E_DIV0,        // división por cero
	E_DOMAIN,      // argumento fuera del dominio
	E_OVERFLOW,    // desbordamiento
	E_NONFINITE,   // resultado no finito (NaN/Inf)
	E_DIM,         // dimensiones incompatibles
	E_SINGULAR,    // matriz singular
	E_TYPE,        // tipo no válido (p.ej. matriz donde se espera escalar)
	E_UNDEF,       // variable o función no definida
	E_ARGS,        // número de argumentos incorrecto
	E_LIMIT,       // límite de complejidad/trabajo superado
	E_RECURSION,   // recursión o referencia circular
	E_NOCONV,      // método numérico no converge
	E_MEMORY,      // sin memoria
	E_NAME,        // nombre no válido o reservado
	E_COUNT
} G3Err;

const char *g3_err_name(G3Err e);

typedef enum { ANG_RAD = 0, ANG_DEG = 1 } AngleMode;
// AUTO: rectangular salvo que el resultado provenga de una entrada polar (r∠θ)
typedef enum { CPLX_RECT = 0, CPLX_POLAR = 1, CPLX_AUTO = 2 } ComplexFormat;

typedef struct {
	AngleMode angle;
	bool complex_mode;      // true: sqrt(-1), ln(-1)... devuelven complejos
	ComplexFormat cfmt;
	int digits;             // cifras significativas mostradas (4..15)
	double tol;             // tolerancia de métodos numéricos
	int max_iter;           // iteraciones máximas de métodos numéricos
	bool symbolic;          // nombres no definidos = símbolos libres (si no: error)
} G3Settings;

void g3_settings_default(G3Settings *s);

// ---- Arena: asignador lineal reiniciable (sin fugas, sin fragmentación) ----
typedef struct {
	uint8_t *buf;
	size_t size, used;
	bool failed;
} Arena;

void arena_init(Arena *a, void *buf, size_t size);
void *arena_alloc(Arena *a, size_t n);
void arena_reset(Arena *a);
static inline size_t arena_mark(const Arena *a) { return a->used; }
static inline void arena_release(Arena *a, size_t mark) { a->used = mark; }
char *arena_strdup(Arena *a, const char *s);

// utilidades de texto
size_t g3_strlcpy(char *dst, const char *src, size_t n);

#endif
