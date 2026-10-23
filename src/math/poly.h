// Forma normal polinómica acotada para el álgebra simbólica.
//
// Una expresión se representa como cociente de dos polinomios multivariables
// (RatF = num/den) con coeficientes Num exactos (fracciones, √, π). Lo que no es
// polinómico (sin(x), sqrt(x), e, ...) se trata como un ÁTOMO opaco.
//
// Simplificaciones que se aplican (todas son identidades exactas):
//   - expansión y agrupación de términos semejantes;
//   - denominador constante -> se divide el numerador;
//   - factor monomio común (x^k) y coeficiente principal del denominador;
//   - numerador igual al denominador -> 1.
// NO se factorizan polinomios ni se cancelan factores no monomios: (x^2-1)/(x-1)
// queda como está. Al cancelar x^k/x^k se supone x != 0 (como cualquier CAS al
// simplificar x/x = 1); la evaluación numérica posterior sigue detectando x = 0.
//
// Límites: POLY_MAX_ATOMS átomos, POLY_MAX_TERMS términos, exponente POLY_MAX_EXP y
// un presupuesto de operaciones por contexto. Si se superan: E_LIMIT, nunca un
// resultado truncado.
#ifndef G3_POLY_H
#define G3_POLY_H

#include "parser/ast.h"

#define POLY_MAX_ATOMS 8
#define POLY_MAX_TERMS 1024
#define POLY_MAX_EXP   64
#define POLY_WORK      4000000L   // productos de términos por contexto

typedef struct {
	Num c;
	uint8_t e[POLY_MAX_ATOMS];
} Mono;

typedef struct {
	int n;
	Mono *t;          // en la arena del contexto
} Poly;

typedef struct {
	Poly num, den;
} RatF;

typedef struct {
	Arena *a;
	const G3Settings *s;
	int natoms;
	char key[POLY_MAX_ATOMS][64];        // texto canónico del átomo
	Node *atom[POLY_MAX_ATOMS];          // AST del átomo (para volver a texto)
	long work;
	G3Err err;
	char msg[80];
	bool approx;                         // algún coeficiente dejó de ser exacto
} PolyCtx;

void poly_ctx_init(PolyCtx *c, Arena *a, const G3Settings *s);

// Construcción
RatF rf_const(PolyCtx *c, Num v);
RatF rf_atom_name(PolyCtx *c, const char *name);       // variable libre
RatF rf_from_node(PolyCtx *c, const Node *n);         // AST -> forma normal
Node *rf_to_node(PolyCtx *c, const RatF *f);          // forma normal -> AST

// Aritmética (los errores quedan en c->err; el resultado es válido si !c->err)
RatF rf_add(PolyCtx *c, const RatF *x, const RatF *y);
RatF rf_sub(PolyCtx *c, const RatF *x, const RatF *y);
RatF rf_mul(PolyCtx *c, const RatF *x, const RatF *y);
RatF rf_div(PolyCtx *c, const RatF *x, const RatF *y);
RatF rf_neg(PolyCtx *c, const RatF *x);
RatF rf_powi(PolyCtx *c, const RatF *x, int64_t k);

bool rf_is_zero(const RatF *f);
bool rf_is_const(const RatF *f, Num *out);            // constante (sin átomos)
bool rf_equal(const RatF *x, const RatF *y);          // igualdad estructural de formas normales
int poly_degree_in(const Poly *p, int atom);
int rf_find_atom(const PolyCtx *c, const char *name); // -1 si no aparece

// Normaliza una expresión: AST -> forma normal -> AST (NULL si error)
Node *sym_normalize(Arena *a, const G3Settings *s, const Node *n, G3Err *err, char *msg, size_t msgn);

#endif
