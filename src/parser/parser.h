// Analizador léxico y sintáctico.
//
// Gramática (de menor a mayor precedencia):
//   stmt    := IDENT '=' expr                      asignación de variable
//            | IDENT '(' IDENT {',' IDENT} ')' '=' expr   definición de función
//            | expr [ '=' expr ]                   expresión o ecuación
//   expr    := term { ('+'|'-') term }
//   term    := unary { ('*'|'/'|implícita) unary }  (izquierda a derecha)
//   unary   := ('-'|'+') unary | power
//   power   := postfix [ '^' unary ]               (asociativa por la derecha)
//   postfix := primary { '!' | '%' | '°' | '²' }
//   primary := NUM | IDENT [ '(' args ')' ] | '(' expr ')' | '[' matriz ']'
//            | '√' postfix | 'π'
//
// Convenciones documentadas:
//   -2^2 = -4         (la potencia liga más que el menos unario)
//   2^-1 = 0.5        (se admite signo en el exponente)
//   2^3^2 = 2^9       (potencia asociativa por la derecha)
//   1/2x = (1/2)·x    (la multiplicación implícita tiene la MISMA precedencia
//                      que * y /, y se evalúa de izquierda a derecha)
//   2x^2 = 2·(x^2), 2sin(x) = 2·sin(x), (a)(b) = a·b, 2(3) = 6
//   √4^2 = (√4)^2     (√ se aplica al operando postfijo inmediato)
//   50% = 0.5         (x% = x/100; "a+b%" es a + b/100)
//   1.5E-3, 2e5       notación científica: 'e'/'E' seguido de dígito o signo+dígito
//   "xy" sin definir  se interpreta como x·y si x e y son nombres conocidos
#ifndef G3_PARSER_H
#define G3_PARSER_H

#include "parser/ast.h"

typedef enum { ST_EXPR, ST_ASSIGN, ST_FUNCDEF, ST_EQUATION } StmtKind;

typedef struct {
	StmtKind kind;
	char name[G3_NAME_MAX];
	int nparams;
	char params[G3_MAX_PARAMS][G3_NAME_MAX];
	Node *lhs;   // expresión, valor asignado o cuerpo de la función
	Node *rhs;   // lado derecho de una ecuación
} Stmt;

typedef struct {
	// devuelve true si el nombre es una variable/función de usuario conocida
	bool (*is_known)(void *ud, const char *name);
	void *ud;
	// nombres locales adicionales (parámetros, variables de gráfica)
	int nlocals;
	const char *locals[8];
	// true: nunca interpretar "a = ..." / "f(x) = ..." como definiciones
	// (modo ecuaciones). Además, "sin(x) = ..." siempre es una ecuación.
	bool equations_only;
} ParseEnv;

typedef struct {
	G3Err err;
	int pos;          // posición (byte) del error
	char msg[64];
} ParseResult;

bool parse_stmt(const char *src, const ParseEnv *env, Arena *arena, Stmt *out, ParseResult *res);
// analiza una expresión (sin '=')
Node *parse_expr(const char *src, const ParseEnv *env, Arena *arena, ParseResult *res);
bool is_valid_name(const char *name);

#endif
