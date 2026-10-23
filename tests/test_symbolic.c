// Pruebas del núcleo simbólico (forma normal polinómica) y de las operaciones
// simbólicas de 2.0.
#include "test.h"
#include "helpers.h"
#include "math/poly.h"
#include "parser/parser.h"
#include "storage/persist.h"
#include <stdlib.h>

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

	SUITE("simbolico: calculadora y matrices");
	th_reset();
	// sin el modo simbólico, un nombre libre sigue siendo un error (regresión)
	CHECK(everr("foo + 1") == E_UNDEF);
	// definiciones diferidas: se reevalúan con las variables globales actuales
	CHECK(everr("A := [a,b;c,d]") == E_OK);
	CHECK_STR(ev("det(A)"), "a*d-b*c");
	CHECK_STR(ev("trans(A)"), "[a,c;b,d]");
	CHECK_STR(ev("trace(A)"), "a+d");
	CHECK_STR(ev("A*A"), "[a^2+b*c,a*b+b*d;a*c+c*d,b*c+d^2]");
	CHECK_STR(ev("A^2 - A*A"), "[0,0;0,0]");
	CHECK_STR(ev("inv(A)"), "[d/(a*d-b*c),-b/(a*d-b*c);-c/(a*d-b*c),a/(a*d-b*c)]");
	CHECK_STR(ev("A*inv(A)"), "[1,0;0,1]");                 // vuelve a ser numérica
	CHECK_STR(ev("2*A - A"), "[a,b;c,d]");
	CHECK_STR(ev("charpoly(A)"), "lambda^2-a*lambda-d*lambda+a*d-b*c");
	ev("a = 2");
	CHECK_STR(ev("det(A)"), "-b*c+2*d");                    // sustitución de globales
	ev("b = 0");
	ev("c = 0");
	ev("d = 5");
	CHECK_STR(ev("det(A)"), "10");                          // ya es numérica
	CHECK(TR.v.kind == VAL_NUM && TR.exact);
	th_reset();
	CHECK_STR(ev("charpoly([1,2;3,4])"), "lambda^2-5*lambda-2");
	CHECK_STR(ev("charpoly([2,0,0;0,3,0;0,0,4])"), "-lambda^3+9*lambda^2-26*lambda+24");
	CHECK(everr("inv([a,a;a,a]) + B := 1") != E_OK);       // sintaxis
	CHECK(everr("M := [x,x;x,x]") == E_OK);
	CHECK(everr("inv(M)") == E_SINGULAR);
	CHECK(everr("rref(M)") == E_TYPE);                      // no admitida en simbólico
	CHECK(everr("Q := [a,b;c,d;e,f]") == E_OK);
	CHECK(everr("det(Q)") == E_DIM);
	CHECK(everr("G := [a,b,c,d;f,g,h,k;m,n,p,q;r,s,t,u]") == E_OK);
	CHECK(everr("det(G)") == E_LIMIT);                      // 16 símbolos > 8 átomos
	CHECK(everr("H := [a,b,c,d;d,a,b,c;c,d,a,b;b,c,d,a]") == E_OK);
	ev("det(H)");
	CHECK(TR.err == E_OK && TR.v.kind == VAL_EXPR);         // 4x4 simbólico (circulante)
	CHECK(everr("K := K + 1") == E_RECURSION);
	// modo simbólico activado en la calculadora
	TS.symbolic = true;
	CHECK_STR(ev("(x+1)^2"), "x^2+2*x+1");
	CHECK_STR(ev("x*y - y*x"), "0");
	CHECK_STR(ev("sin(x)^2 + sin(x)^2"), "2*sin(x)^2");
	CHECK_STR(ev("diff(x^3, x) + 1"), "3*x^2+1");
	CHECK_STR(ev("a(x+1)"), "a*x+a");
	CHECK_STR(ev("p = (a+b)^2"), "a^2+2*a*b+b^2");
	ev("a = 1");
	CHECK_STR(ev("p"), "b^2+2*b+1");
	CHECK(everr("x/0") == E_DIV0);
	CHECK(everr("x + i") == E_TYPE);
	TS.symbolic = false;
	CHECK(everr("z + 1") == E_UNDEF);
	th_reset();

	SUITE("simbolico: persistencia de definiciones diferidas");
	CHECK(everr("F := [a,b;c,w]") == E_OK);
	CHECK(everr("g(x) = x^2") == E_OK);
	CHECK(everr("s = 3") == E_OK);
	const char *t = getenv("TEMP");
	char path[512];
	snprintf(path, sizeof path, "%s/g3_lazy_test.txt", t ? t : ".");
	CHECK(defs_save(&TST, path));
	symtab_clear(&TST);
	int loaded = 0;
	CHECK(defs_load(&TST, &TS, path, &loaded) == 0 && loaded == 3);
	CHECK_STR(ev("det(F)"), "a*w-b*c");
	CHECK_STR(ev("g(s)"), "9");
	remove(path);
	th_reset();
}
