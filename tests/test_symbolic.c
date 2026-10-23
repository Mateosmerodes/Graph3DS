// Pruebas del núcleo simbólico (forma normal polinómica) y de las operaciones
// simbólicas de 2.0.
#include "test.h"
#include "helpers.h"
#include "math/poly.h"
#include "parser/parser.h"

static uint8_t sbuf[512 * 1024];

// normaliza el texto y lo devuelve impreso ("ERR:<código>" si falla)
static const char *norm(const char *src)
{
	static char out[512];
	Arena a;
	arena_init(&a, sbuf, sizeof sbuf);
	ParseResult pr;
	Node *n = parse_expr(src, NULL, &a, &pr);
	if (!n) { snprintf(out, sizeof out, "PARSE:%d", (int)pr.err); return out; }
	G3Err e;
	char msg[80];
	Node *r = sym_normalize(&a, &TS, n, &e, msg, sizeof msg);
	if (!r) { snprintf(out, sizeof out, "ERR:%d", (int)e); return out; }
	if (!ast_print(r, out, sizeof out)) snprintf(out, sizeof out, "ERR:print");
	return out;
}

void test_poly(void)
{
	SUITE("simbolico: forma normal");
	th_reset();
	CHECK_STR(norm("a+a"), "2*a");
	CHECK_STR(norm("a*b - b*a"), "0");
	CHECK_STR(norm("(a+b)^2"), "a^2+2*a*b+b^2");
	CHECK_STR(norm("(a-b)*(a+b)"), "a^2-b^2");
	CHECK_STR(norm("(x+1)^3 - x^3"), "3*x^2+3*x+1");
	CHECK_STR(norm("x/x"), "1");
	CHECK_STR(norm("(2x)/(4x^2)"), "1/(2*x)");
	CHECK_STR(norm("a/2 + a/3"), "5/6*a");
	CHECK_STR(norm("1/a + 1/b"), "(a+b)/(a*b)");
	CHECK_STR(norm("(x^2-1)/(x-1)"), "(x^2-1)/(x-1)");    // no se factoriza (documentado)
	CHECK_STR(norm("sqrt(2)*sqrt(2)*a"), "2*a");          // coeficientes exactos
	CHECK_STR(norm("pi*a + pi*a"), "2*pi*a");
	CHECK_STR(norm("sin(x) + sin(x)"), "2*sin(x)");       // átomo opaco
	CHECK_STR(norm("sin(x+x) - sin(2x)"), "0");           // argumentos normalizados
	CHECK_STR(norm("x^-2 * x^3"), "x");
	CHECK_STR(norm("2^3 * a"), "8*a");
	CHECK_STR(norm("e*e"), "e^2");
	CHECK_STR(norm("a*b*c*d - d*c*b*a + 1"), "1");
	CHECK_STR(norm("1/(a-a)"), "ERR:2");                  // división por cero
	CHECK_STR(norm("a*i"), "ERR:8");                      // complejos simbólicos no admitidos
	CHECK_STR(norm("a+b+c+d+f+g+h+k+m"), "ERR:11");       // más de 8 átomos
	CHECK_STR(norm("(a+b+c+d)^64"), "ERR:11");            // explosión de términos acotada
	CHECK_STR(norm("x^100"), "ERR:11");                   // exponente máximo
	CHECK_STR(norm("0.5*a + 1/2*a"), "a");
}
