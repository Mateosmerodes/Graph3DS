// Pruebas del motor matemático: análisis, aritmética, exactos, complejos,
// matrices, ecuaciones, cálculo y símbolos.
#include "test.h"
#include "helpers.h"
#include "parser/parser.h"
#include "math/rational.h"
#include "math/matrix.h"
#include "math/equation.h"
#include "math/numeric.h"
#include "math/symdiff.h"

#define TOL 1e-12

void test_parser(void)
{
	SUITE("parser");
	th_reset();
	static uint8_t buf[256 * 1024];
	Arena a;
	arena_init(&a, buf, sizeof buf);
	ParseResult pr;
	Stmt st;
	char p[256];

	// precedencia y asociatividad (impresión con paréntesis mínimos)
	Node *n = parse_expr("2+3*4", NULL, &a, &pr);
	CHECK(n && n->type == N_ADD);
	n = parse_expr("-2^2", NULL, &a, &pr);
	CHECK(n && n->type == N_NEG && n->k[0]->type == N_POW);
	n = parse_expr("2^3^2", NULL, &a, &pr);
	CHECK(n && n->type == N_POW && n->k[1]->type == N_POW);
	n = parse_expr("1/2x", &(ParseEnv){.nlocals = 1, .locals = {"x"}}, &a, &pr);
	CHECK(n && n->type == N_MUL && n->k[0]->type == N_DIV);
	n = parse_expr("2x^2", &(ParseEnv){.nlocals = 1, .locals = {"x"}}, &a, &pr);
	CHECK(n && n->type == N_MUL && n->k[1]->type == N_POW);
	n = parse_expr("xy", &(ParseEnv){.nlocals = 2, .locals = {"x", "y"}}, &a, &pr);
	CHECK(n && n->type == N_MUL);
	n = parse_expr("sin(x)cos(x)", &(ParseEnv){.nlocals = 1, .locals = {"x"}}, &a, &pr);
	CHECK(n && n->type == N_MUL);
	CHECK(ast_print(parse_expr("-(a+b)*c^(-1)", NULL, &a, &pr), p, sizeof p));
	CHECK_STR(p, "-(a+b)*c^(-1)");
	CHECK(ast_print(parse_expr("a-(b-c)", NULL, &a, &pr), p, sizeof p));
	CHECK_STR(p, "a-(b-c)");
	CHECK(ast_print(parse_expr("(a^b)^c", NULL, &a, &pr), p, sizeof p));
	CHECK_STR(p, "(a^b)^c");

	// errores de sintaxis
	CHECK(!parse_expr("2+", NULL, &a, &pr) && pr.err == E_SYNTAX);
	CHECK(!parse_expr("(2+3", NULL, &a, &pr) && pr.err == E_SYNTAX);
	CHECK(!parse_expr("2+3)", NULL, &a, &pr) && pr.err == E_SYNTAX);
	CHECK(!parse_expr("2 3", NULL, &a, &pr) && pr.err == E_SYNTAX);
	CHECK(!parse_expr("sin 2", NULL, &a, &pr) && pr.err == E_SYNTAX);
	CHECK(!parse_expr("2$3", NULL, &a, &pr) && pr.err == E_SYNTAX);
	CHECK(!parse_expr("", NULL, &a, &pr) && pr.err == E_SYNTAX);
	CHECK(!parse_expr("sqrt(1,2)", NULL, &a, &pr) && pr.err == E_ARGS);
	CHECK(!parse_expr("[1,2;3]", NULL, &a, &pr) && pr.err == E_DIM);
	// límites de complejidad: no bloquea ni desborda la pila
	{
		static char deep[600];
		int k = 0;
		for (int i = 0; i < 200; i++) deep[k++] = '(';
		deep[k++] = '1';
		for (int i = 0; i < 200; i++) deep[k++] = ')';
		deep[k] = 0;
		CHECK(!parse_expr(deep, NULL, &a, &pr));
	}

	// sentencias
	CHECK(parse_stmt("a = 2", NULL, &a, &st, &pr) && st.kind == ST_ASSIGN && !strcmp(st.name, "a"));
	CHECK(parse_stmt("f(x) = sin(x)", NULL, &a, &st, &pr) && st.kind == ST_FUNCDEF && st.nparams == 1);
	CHECK(parse_stmt("h(x,y) = x*y", NULL, &a, &st, &pr) && st.kind == ST_FUNCDEF && st.nparams == 2);
	CHECK(parse_stmt("x^2 = 4", &(ParseEnv){.nlocals = 1, .locals = {"x"}}, &a, &st, &pr) && st.kind == ST_EQUATION);
	CHECK(!parse_stmt("sin = 2", NULL, &a, &st, &pr) && pr.err == E_NAME);
	CHECK(!parse_stmt("f(x,x) = 2", NULL, &a, &st, &pr) && pr.err == E_NAME);
	CHECK(!parse_stmt("pi(x) = 2", NULL, &a, &st, &pr) && pr.err == E_NAME);
	CHECK(parse_stmt("sin(x) = 1/2", NULL, &a, &st, &pr) && st.kind == ST_EQUATION);
	CHECK(parse_stmt("y = 2x", &(ParseEnv){.equations_only = true}, &a, &st, &pr) && st.kind == ST_EQUATION);
}

void test_arith(void)
{
	SUITE("aritmetica");
	th_reset();
	CHECK_STR(ev("2+3*4"), "14");
	CHECK_STR(ev("(2+3)*4"), "20");
	CHECK_STR(ev("sqrt(9)"), "3");
	CHECK_STR(ev("2^10"), "1024");
	CHECK_STR(ev("-2^2"), "-4");
	CHECK_STR(ev("(-2)^2"), "4");
	CHECK_STR(ev("2^3^2"), "512");
	CHECK_STR(ev("2^-1"), "1/2");
	CHECK_STR(ev("10-4-3"), "3");
	CHECK_STR(ev("100/10/5"), "2");
	CHECK_STR(ev("2(3+4)"), "14");
	CHECK_STR(ev("(1+1)(2+2)"), "8");
	CHECK_STR(ev("5!"), "120");
	CHECK_STR(ev("20!"), "2432902008176640000");
	CHECK_NEAR(evd("21!"), 51090942171709440000.0, 1e-12);
	CHECK_STR(ev("50%"), "1/2");
	CHECK_STR(ev("200+10%"), "2001/10");
	CHECK_STR(ev("abs(-7)"), "7");
	CHECK_STR(ev("round(2.5)"), "3");
	CHECK_STR(ev("round(-2.5)"), "-3");
	CHECK_STR(ev("round(3.14159, 2)"), "157/50");
	CHECK_STR(ev("floor(-1.5)"), "-2");
	CHECK_STR(ev("ceil(1.2)"), "2");
	CHECK_STR(ev("mod(17, 5)"), "2");
	CHECK_STR(ev("mod(-7, 3)"), "2");
	CHECK_STR(ev("gcd(12, 18)"), "6");
	CHECK_STR(ev("lcm(4, 6)"), "12");
	CHECK_STR(ev("nCr(5,2)"), "10");
	CHECK_STR(ev("nPr(5,2)"), "20");
	// notación científica y decimal
	CHECK_STR(ev("1.5E3"), "1500");
	CHECK_STR(ev("2e-3"), "1/500");
	CHECK_STR(ev("0.1+0.2"), "3/10");
	CHECK_NEAR(evd("6.02E23*2"), 1.204e24, 1e-12);
	CHECK_STR(ev("2e"), ev("2*e"));
	// trigonometría (radianes por defecto)
	CHECK_STR(ev("sin(pi/2)"), "1");
	CHECK_NEAR(evd("sin(1)"), sin(1.0), TOL);
	CHECK_NEAR(evd("cos(2)"), cos(2.0), TOL);
	CHECK_NEAR(evd("tan(0.5)"), tan(0.5), TOL);
	CHECK_NEAR(evd("asin(0.3)"), asin(0.3), TOL);
	CHECK_NEAR(evd("atan(2)"), atan(2.0), TOL);
	CHECK_NEAR(evd("sinh(1)"), sinh(1.0), TOL);
	CHECK_NEAR(evd("acosh(2)"), acosh(2.0), TOL);
	CHECK_NEAR(evd("atanh(0.5)"), atanh(0.5), TOL);
	// grados
	TS.angle = ANG_DEG;
	CHECK_STR(ev("sin(30)"), "1/2");
	CHECK_STR(ev("cos(60)"), "1/2");
	CHECK_STR(ev("tan(45)"), "1");
	CHECK_STR(ev("asin(1/2)"), "30");
	CHECK_NEAR(evd("sin(10)"), sin(10 * M_PI / 180), TOL);
	CHECK(everr("tan(90)") == E_DOMAIN);
	TS.angle = ANG_RAD;
	CHECK_STR(ev("30°"), "pi/6");
	CHECK_STR(ev("sin(30°)"), "1/2");
	CHECK_STR(ev("rad(180)"), "pi");
	CHECK_STR(ev("deg(pi/4)"), "45");
	// logaritmos y exponenciales (log = decimal, ln = natural)
	CHECK_STR(ev("log(100)"), "2");
	CHECK_STR(ev("log(1/1000)"), "-3");
	CHECK_STR(ev("log(8,2)"), "3");
	CHECK_NEAR(evd("log(50)"), log10(50.0), TOL);
	CHECK_NEAR(evd("ln(e)"), 1.0, TOL);
	CHECK_STR(ev("ln(1)"), "0");
	CHECK_NEAR(evd("exp(2)"), exp(2.0), TOL);
	CHECK_NEAR(evd("e^2"), exp(2.0), TOL);
	// raíces
	CHECK_STR(ev("root(27,3)"), "3");
	CHECK_STR(ev("cbrt(-8)"), "-2");
	CHECK_STR(ev("(-8)^(1/3)"), "-2");
	CHECK_STR(ev("16^(3/4)"), "8");
	CHECK_NEAR(evd("root(10,3)"), cbrt(10.0), TOL);
	// errores
	CHECK(everr("1/0") == E_DIV0);
	CHECK(everr("5/(2-2)") == E_DIV0);
	CHECK(everr("0^0") == E_DOMAIN);
	CHECK(everr("0^-1") == E_DIV0);
	CHECK(everr("sqrt(-1)") == E_DOMAIN);
	CHECK(everr("ln(0)") == E_DOMAIN);
	CHECK(everr("ln(-2)") == E_DOMAIN);
	CHECK(everr("asin(2)") == E_DOMAIN);
	CHECK(everr("(-1)!") == E_DOMAIN);
	CHECK(everr("10^400") == E_OVERFLOW);
	CHECK(everr("exp(1000)") == E_OVERFLOW);
	CHECK(everr("200!") == E_OVERFLOW);
	CHECK(everr("foo + 1") == E_UNDEF);
	CHECK(everr("2+") == E_SYNTAX);
	// el motor se recupera tras errores
	CHECK_STR(ev("1+1"), "2");
}

void test_exact(void)
{
	SUITE("exactos y fracciones");
	th_reset();
	Rat r;
	CHECK(rat_make(6, -8, &r) && r.p == -3 && r.q == 4);
	CHECK(rat_make(0, 5, &r) && r.p == 0 && r.q == 1);
	Rat a = {1, 3}, b = {1, 6};
	CHECK(rat_add(a, b, &r) && r.p == 1 && r.q == 2);
	CHECK(rat_mul(a, b, &r) && r.p == 1 && r.q == 18);
	CHECK(rat_div(a, b, &r) && r.p == 2 && r.q == 1);
	CHECK(!rat_div(a, (Rat){0, 1}, &r));
	CHECK(rat_cmp((Rat){1, 3}, (Rat){1, 2}) < 0);
	CHECK(rat_cmp((Rat){-1, 3}, (Rat){-1, 2}) > 0);
	CHECK(rat_cmp((Rat){INT64_MAX, 3}, (Rat){INT64_MAX - 1, 3}) > 0);
	CHECK(rat_cmp((Rat){2, 4}, (Rat){1, 2}) == 0);
	// desbordamiento detectado
	CHECK(!rat_mul((Rat){INT64_MAX, 1}, (Rat){2, 1}, &r));
	int64_t c, s;
	CHECK(i64_sqfree(72, &c, &s) && c == 6 && s == 2);
	CHECK(i64_sqfree(13, &c, &s) && c == 1 && s == 13);

	CHECK_STR(ev("1/3+1/6"), "1/2");
	CHECK_STR(ev("2/4"), "1/2");
	CHECK_STR(ev("-6/8"), "-3/4");
	CHECK_STR(ev("(2/3)^2"), "4/9");
	CHECK_STR(ev("(2/3)^-2"), "9/4");
	CHECK_STR(ev("0.75"), "3/4");
	CHECK_STR(ev("1/3*3"), "1");
	CHECK_STR(ev("sqrt(8)"), "2*sqrt(2)");
	CHECK_STR(evp("sqrt(8)"), "2\xE2\x88\x9A" "2");
	CHECK_STR(ev("sqrt(1/2)"), "sqrt(2)/2");
	CHECK_STR(ev("sqrt(2)*sqrt(3)"), "sqrt(6)");
	CHECK_STR(ev("sqrt(2)*sqrt(2)"), "2");
	CHECK_STR(ev("sqrt(12)/sqrt(3)"), "2");
	CHECK_STR(ev("1/sqrt(2)"), "sqrt(2)/2");
	CHECK_STR(ev("sqrt(2)+sqrt(2)"), "2*sqrt(2)");
	CHECK_STR(ev("2*pi"), "2*pi");
	CHECK_STR(evp("pi/2"), "\xCF\x80/2");
	CHECK_STR(ev("pi/pi"), "1");
	CHECK_STR(ev("1/(2pi)"), "1/(2*pi)");
	CHECK_STR(ev("sqrt(2)^3"), "2*sqrt(2)");
	CHECK_STR(ev("cos(pi/4)"), "sqrt(2)/2");
	CHECK_STR(ev("sin(pi/3)"), "sqrt(3)/2");
	CHECK_STR(ev("tan(pi/6)"), "sqrt(3)/3");
	CHECK_STR(ev("cos(pi)"), "-1");
	CHECK_STR(ev("sin(7pi/6)"), "-1/2");
	CHECK_STR(ev("acos(-1/2)"), "2*pi/3");
	CHECK_STR(ev("atan(1)"), "pi/4");
	// formas incompatibles -> aproximación (marcada como no exacta)
	ev("sqrt(2)+1");
	CHECK(!TR.exact);
	CHECK_NEAR(evd("sqrt(2)+1"), sqrt(2.0) + 1, TOL);
	ev("pi+1");
	CHECK(!TR.exact);
	ev("1/3");
	CHECK(TR.exact);
	ev("sin(1)");
	CHECK(!TR.exact);
	// enteros grandes: pasa a aproximación en vez de desbordar
	ev("3^50");
	CHECK(!TR.exact && TR.err == E_OK);
	CHECK_NEAR(evd("3^50"), pow(3, 50), 1e-12);
	ev("2^62");
	CHECK(TR.exact);
	ev("frac(approx(1/3))");
	CHECK(TR.v.kind == VAL_TEXT);
	// formato decimal
	char b2[64];
	fmt_double(1234567.891, 10, b2, sizeof b2);
	CHECK_STR(b2, "1234567.891");
	fmt_double(1.5e-7, 10, b2, sizeof b2);
	CHECK_STR(b2, "1.5E-7");
	fmt_double(6.02e23, 10, b2, sizeof b2);
	CHECK_STR(b2, "6.02E23");
	fmt_double(-0.000001234, 4, b2, sizeof b2);
	CHECK_STR(b2, "-0.000001234");
	fmt_double(1.0 / 3.0, 10, b2, sizeof b2);
	CHECK_STR(b2, "0.3333333333");
	fmt_double(2.0 / 3.0, 4, b2, sizeof b2);
	CHECK_STR(b2, "0.6667");
}

void test_complex(void)
{
	SUITE("complejos");
	th_reset();
	CHECK_STR(ev("(1+2i)+(3-i)"), "4+i");
	CHECK_STR(ev("(1+2i)*(3-i)"), "5+5i");
	CHECK_STR(ev("(1+2i)/(1-i)"), "-0.5+1.5i");
	CHECK_STR(ev("i^2"), "-1");
	CHECK_STR(ev("i*i*i"), "-i");
	CHECK_STR(ev("conj(3+4i)"), "3-4i");
	CHECK_STR(ev("abs(3+4i)"), "5");
	CHECK_STR(ev("re(3+4i)"), "3");
	CHECK_STR(ev("im(3+4i)"), "4");
	CHECK_NEAR(evd("arg(1+i)"), M_PI / 4, TOL);
	CHECK_NEAR(evd("arg(-1)"), M_PI, TOL);
	CHECK(everr("(1+i)/0") == E_DIV0);
	CHECK(everr("1/(0*i)") == E_DIV0);
	// modo real: sqrt(-4) es error; modo complejo: 2i
	CHECK(everr("sqrt(-4)") == E_DOMAIN);
	TS.complex_mode = true;
	CHECK_STR(ev("sqrt(-4)"), "2i");
	ev("ln(-1)");
	CHECK(TR.v.n.kind == NUM_COMPLEX);
	CHECK_NEAR(TR.v.n.im, M_PI, TOL);
	CHECK_NEAR(TR.v.n.re, 0, TOL);
	ev("(-8)^(1/2)");
	CHECK(TR.v.n.kind == NUM_COMPLEX);
	CHECK_NEAR(TR.v.n.im, sqrt(8.0), 1e-12);
	ev("e^(i*pi)");
	CHECK_NEAR(TR.v.n.re, -1, 1e-12);
	CHECK_NEAR(TR.v.n.im, 0, 1e-12);
	ev("sin(i)");
	CHECK_NEAR(TR.v.n.im, sinh(1.0), 1e-12);
	ev("asin(2)");
	CHECK(TR.err == E_OK && TR.v.n.kind == NUM_COMPLEX);
	CHECK_NEAR(TR.v.n.re, M_PI / 2, 1e-12);
	// polar
	ev("polar(2, pi/2)");
	CHECK_NEAR(TR.v.n.im, 2, 1e-12);
	CHECK_NEAR(TR.v.n.re, 0, 1e-12);
	TS.cfmt = CPLX_POLAR;
	CHECK_STR(ev("1+i"), "polar(1.414213562,0.7853981634)");
	TS.cfmt = CPLX_RECT;
	// raíz principal y singularidades
	ev("atan(i)");
	CHECK(TR.err == E_DOMAIN);
	ev("sqrt(-1-0i)");
	CHECK_NEAR(TR.v.n.im, 1, TOL);
	TS.complex_mode = false;
}

void test_matrix(void)
{
	SUITE("matrices y vectores");
	th_reset();
	CHECK_STR(ev("[1,2;3,4]+[1,1;1,1]"), "[2,3;4,5]");
	CHECK_STR(ev("[1,2;3,4]-[1,1;1,1]"), "[0,1;2,3]");
	CHECK_STR(ev("[1,2;3,4]*[5,6;7,8]"), "[19,22;43,50]");
	CHECK_STR(ev("2*[1,2;3,4]"), "[2,4;6,8]");
	CHECK_STR(ev("[1,2;3,4]/2"), "[1/2,1;3/2,2]");
	CHECK_STR(ev("trans([1,2,3;4,5,6])"), "[1,4;2,5;3,6]");
	CHECK_STR(ev("[[1,2],[3,4]]"), "[1,2;3,4]");
	CHECK_STR(ev("det([1,2;3,4])"), "-2");
	CHECK_STR(ev("det([2,0,0;0,3,0;0,0,4])"), "24");
	CHECK_STR(ev("det([6,1,1;4,-2,5;2,8,7])"), "-306");
	CHECK_STR(ev("det([1,2;2,4])"), "0");
	CHECK_STR(ev("inv([1,2;3,4])"), "[-2,1;3/2,-1/2]");
	CHECK_STR(ev("inv([2,1;1,1])*[2,1;1,1]"), "[1,0;0,1]");
	CHECK_STR(ev("[1,2;3,4]^-1"), "[-2,1;3/2,-1/2]");
	CHECK_STR(ev("[1,1;0,1]^5"), "[1,5;0,1]");
	CHECK(everr("inv([1,2;2,4])") == E_SINGULAR);
	CHECK(everr("[1,2]+[1,2,3]") == E_DIM);
	CHECK(everr("[1,2;3,4]*[1,2,3]") == E_DIM);
	CHECK(everr("det([1,2,3])") == E_DIM);
	CHECK(everr("[1,2]^2") == E_DIM);
	CHECK(everr("sin([1,2])") == E_TYPE);
	CHECK(everr("ident(9)") == E_LIMIT);
	CHECK_STR(ev("ident(3)"), "[1,0,0;0,1,0;0,0,1]");
	CHECK_STR(ev("trace([1,2;3,4])"), "5");
	CHECK_STR(ev("rank([1,2;2,4])"), "1");
	CHECK_STR(ev("rref([1,2,3;4,5,6])"), "[1,0,-1;0,1,2]");
	// sistemas lineales: x+y=3, x-y=1 -> (2,1)
	CHECK_STR(ev("linsolve([1,1;1,-1],[3,1])"), "[2;1]");
	CHECK_STR(ev("linsolve([2,1,-1;-3,-1,2;-2,1,2],[8;-11;-3])"), "[2;3;-1]");
	CHECK(everr("linsolve([1,1;2,2],[1,2])") == E_SINGULAR);
	// sistema aproximado (coeficientes decimales -> siguen siendo exactos)
	ev("linsolve([0.5,1.5;2,1],[1,2])");
	CHECK(TR.err == E_OK);
	ev("linsolve([sqrt(2),1;1,1],[1,2])");
	CHECK(TR.err == E_OK && TR.v.kind == VAL_MAT);
	CHECK_NEAR(num_to_double(&TR.v.m->e[0]), -1.0 / (sqrt(2.0) - 1.0), 1e-12);
	// vectores
	CHECK_STR(ev("dot([1,2,3],[4,5,6])"), "32");
	CHECK_STR(ev("cross([1,0,0],[0,1,0])"), "[0,0,1]");
	CHECK_STR(ev("cross([1,2,3],[4,5,6])"), "[-3,6,-3]");
	CHECK_STR(ev("norm([3,4])"), "5");
	CHECK_STR(ev("norm([1,1])"), "sqrt(2)");
	CHECK(everr("cross([1,2],[3,4])") == E_DIM);
	CHECK(everr("dot([1,2],[1,2,3])") == E_DIM);
	CHECK(everr("[1,i]") == E_TYPE);
	// matrices en variables
	CHECK_STR(ev("A = [1,2;3,4]"), "[1,2;3,4]");
	CHECK_STR(ev("det(A)"), "-2");
	CHECK_STR(ev("A*A"), "[7,10;15,22]");
}

void test_equation(void)
{
	SUITE("ecuaciones");
	th_reset();
	static uint8_t buf[256 * 1024];
	Arena a;
	EqSolution s;
	char msg[96], o[64];

#define SOLVE(src, lo, hi) (arena_init(&a, buf, sizeof buf), eq_solve_text(src, "x", lo, hi, &TS, &TST, &a, &s, msg, sizeof msg))

	CHECK(SOLVE("2x+3 = 7", -10, 10) == E_OK);
	CHECK(s.degree == 1 && s.nroots == 1 && s.roots[0].exact);
	fmt_num(&s.roots[0].re, &TS, false, true, o, sizeof o);
	CHECK_STR(o, "2");
	CHECK(SOLVE("x/3 - 1/2 = 0", -10, 10) == E_OK);
	fmt_num(&s.roots[0].re, &TS, false, true, o, sizeof o);
	CHECK_STR(o, "3/2");
	// cuadráticas
	CHECK(SOLVE("x^2 - 5x + 6 = 0", -10, 10) == E_OK);
	CHECK(s.degree == 2 && s.nroots == 2);
	fmt_num(&s.roots[0].re, &TS, false, true, o, sizeof o); CHECK_STR(o, "2");
	fmt_num(&s.roots[1].re, &TS, false, true, o, sizeof o); CHECK_STR(o, "3");
	CHECK(SOLVE("x^2 = 2", -10, 10) == E_OK);
	CHECK(s.nroots == 2 && s.roots[1].exact);
	fmt_num(&s.roots[1].re, &TS, false, true, o, sizeof o); CHECK_STR(o, "sqrt(2)");
	fmt_num(&s.roots[0].re, &TS, false, true, o, sizeof o); CHECK_STR(o, "-sqrt(2)");
	CHECK(SOLVE("x^2 + 2x + 1 = 0", -10, 10) == E_OK);
	CHECK(s.nroots == 1);
	fmt_num(&s.roots[0].re, &TS, false, true, o, sizeof o); CHECK_STR(o, "-1");
	CHECK(SOLVE("x^2 + 1 = 0", -10, 10) == E_OK);
	CHECK(s.nroots == 2 && s.roots[0].complex);
	fmt_num(&s.roots[1].im, &TS, false, true, o, sizeof o); CHECK_STR(o, "1");
	CHECK(SOLVE("(x-1)(x+4) = 0", -10, 10) == E_OK);
	CHECK(s.nroots == 2);
	CHECK_NEAR(num_to_double(&s.roots[0].re), -4, TOL);
	// sin solución / identidad
	CHECK(SOLVE("x + 1 = x + 2", -10, 10) == E_OK && s.status == EQ_NO_SOLUTION);
	CHECK(SOLVE("2(x+1) = 2x + 2", -10, 10) == E_OK && s.status == EQ_ALL_X);
	// no lineales (numérico)
	{ G3Err e_ = SOLVE("cos(x) = x", -10, 10); CHECK_MSG(e_ == E_OK, "err %d: %s", (int)e_, msg); }
	CHECK(s.nroots == 1 && !s.roots[0].exact);
	CHECK_NEAR(num_to_double(&s.roots[0].re), 0.7390851332151607, 1e-9);
	CHECK(SOLVE("sin(x) = 0", -4, 4) == E_OK);
	CHECK(s.nroots == 3);
	CHECK_NEAR(num_to_double(&s.roots[0].re), -M_PI, 1e-9);
	CHECK_NEAR(num_to_double(&s.roots[2].re), M_PI, 1e-9);
	// cúbica: ahora como polinomio -> las 3 raíces (1 real + par complejo), verificadas
	CHECK(SOLVE("x^3 - 2x - 5 = 0", -10, 10) == E_OK);
	CHECK(s.nroots == 3 && s.degree == 3);
	{
		int real = -1;
		for (int i = 0; i < s.nroots; i++) { CHECK(s.roots[i].residual < 1e-12); if (!s.roots[i].complex) real = i; }
		CHECK(real >= 0);
		if (real >= 0) CHECK_NEAR(num_to_double(&s.roots[real].re), 2.0945514815423265, 1e-9);
	}
	// raíz cuádruple: exacta con multiplicidad
	CHECK(SOLVE("(x-1)^4 = 0", -3, 3) == E_OK);
	CHECK(s.nroots == 1 && s.roots[0].exact && s.roots[0].mult == 4);
	CHECK_NEAR(num_to_double(&s.roots[0].re), 1.0, 0);
	// grado 4 con raíces racionales y complejas: x^4 - 1 = 0 -> ±1, ±i exactas
	CHECK(SOLVE("x^4 = 1", -3, 3) == E_OK && s.nroots == 4);
	{ bool all = true; for (int i = 0; i < s.nroots; i++) all &= s.roots[i].exact; CHECK(all); }
	// coeficientes complejos: x^2 - (1+i)x + i = 0 -> 1 e i
	CHECK(SOLVE("x^2 - (1+i)x + i = 0", -3, 3) == E_OK && s.nroots == 2);
	{ bool ok = true; for (int i = 0; i < s.nroots; i++) ok &= s.roots[i].residual < 1e-12; CHECK(ok); }
	// grado 5: fuera del alcance del polinomio -> búsqueda numérica en el intervalo
	CHECK(SOLVE("x^5 - x - 1 = 0", -3, 3) == E_OK && s.degree == -1 && s.nroots == 1);
	// polos: tan(x) = 0 en [1,2] no tiene raíces (el polo pi/2 se descarta)
	CHECK(SOLVE("tan(x) = 0", 1, 2) == E_OK);
	CHECK(s.nroots == 0);
	CHECK(SOLVE("1/x = 0", -1, 1) == E_OK);
	CHECK(s.nroots == 0);
	// sin raíces reales
	CHECK(SOLVE("exp(x) = 0", -10, 10) == E_OK && s.status == EQ_NONE_FOUND);

	// métodos numéricos directos con detección de no convergencia
	CHECK_NEAR(evd("solve(x^2-2, x, 1)"), sqrt(2.0), 1e-9);
	CHECK(everr("solve(x^2+1, x, 1)") == E_NOCONV);
	CHECK(everr("solve(exp(x), x, 0)") == E_NOCONV);
	CHECK_NEAR(evd("bisect(x^3-x-2, x, 1, 2)"), 1.5213797068045676, 1e-9);
	CHECK(everr("bisect(x^2+1, x, -1, 1)") == E_NOCONV);
	CHECK(everr("bisect(1/x, x, -1, 2)") == E_NOCONV);
	// Newton: f con derivada nula en el punto inicial
	CHECK(everr("solve(x^2-4, x, 0)") == E_NOCONV);
}

static double f_poly(void *ud, double x, G3Err *e) { (void)ud; (void)e; return 3 * x * x * x - 2 * x + 1; }
static double f_inv(void *ud, double x, G3Err *e) { (void)ud; (void)e; return 1.0 / x; }

void test_calculus(void)
{
	SUITE("derivadas e integrales");
	th_reset();
	NumResult r;
	CHECK(nd_derivative(f_poly, NULL, 2.0, &r) == E_OK);
	CHECK_NEAR(r.value, 9 * 4 - 2, 1e-9);
	CHECK(nd_derivative(f_inv, NULL, 0.0, &r) == E_DOMAIN);
	CHECK(nd_integrate(f_poly, NULL, 0, 2, 1e-12, 100, &r) == E_OK);
	CHECK_NEAR(r.value, 3.0 * 16 / 4 - 4 + 2, 1e-10);
	// por la calculadora
	CHECK_STR(ev("deriv(x^3, x, 2)"), "12");         // exacto (simbólico verificado)
	CHECK_NEAR(evd("deriv(sin(x), x, 1)"), cos(1.0), 1e-9);
	CHECK_NEAR(evd("deriv(exp(x)*x, x, 0.5)"), exp(0.5) * 1.5, 1e-9);
	CHECK(everr("deriv(abs(x), x, 0)") == E_DOMAIN);
	CHECK(everr("deriv(1/x, x, 0)") == E_DOMAIN);
	CHECK(everr("deriv(sqrt(x), x, -1)") == E_DOMAIN);
	CHECK_NEAR(evd("integ(x^2, x, 0, 3)"), 9.0, 1e-10);
	CHECK_NEAR(evd("integ(sin(x), x, 0, pi)"), 2.0, 1e-10);
	CHECK_NEAR(evd("integ(exp(-x^2), x, -5, 5)"), sqrt(M_PI), 1e-9);
	CHECK_NEAR(evd("integ(1/sqrt(x), x, 0, 1)"), 2.0, 1e-4);   // singularidad integrable
	CHECK_NEAR(evd("integ(x^2, x, 3, 0)"), -9.0, 1e-10);
	CHECK(everr("integ(1/x, x, -1, 1)") != E_OK);                // no integrable
	ev("integ(x, x, 0, 1)");
	CHECK(TR.numeric && !TR.exact);
	CHECK_STR(ev("sum(k, k, 1, 100)"), "5050");
	CHECK_STR(ev("sum(1/k^2, k, 1, 3)"), "49/36");
	CHECK_STR(ev("prod(k, k, 1, 5)"), "120");
	// derivación simbólica
	CHECK_STR(ev("diff(x^2, x)"), "2*x");
	CHECK_STR(ev("diff(x^3 + 2x, x)"), "3*x^2+2");
	CHECK_STR(ev("diff(sin(x), x)"), "cos(x)");
	CHECK_STR(ev("diff(exp(2x), x)"), "2*exp(2*x)");
	CHECK_STR(ev("diff(ln(x), x)"), "1/x");
	CHECK_STR(ev("diff(5, x)"), "0");
	CHECK(everr("diff(floor(x), x)") == E_TYPE);
	// en grados la regla de la cadena incluye pi/180
	TS.angle = ANG_DEG;
	CHECK_STR(ev("diff(sin(x), x)"), "pi/180*cos(x)");
	CHECK_NEAR(evd("deriv(sin(x), x, 60)"), M_PI / 180 * 0.5, 1e-9);
	TS.angle = ANG_RAD;
}

void test_symbols(void)
{
	SUITE("variables y funciones");
	th_reset();
	ev("a = 2");
	CHECK_MSG(TR.err == E_OK, "%s", TR.msg);
	CHECK_STR(ev("a = 2"), "2");
	CHECK_STR(ev("a*3"), "6");
	CHECK_STR(ev("3a"), "6");
	CHECK_STR(ev("a(4)"), "8");
	CHECK(everr("f(x) = sin(x)") == E_OK);
	CHECK_STR(ev("f(pi/2)"), "1");
	CHECK(everr("g(x) = x^2 + a") == E_OK);
	CHECK_STR(ev("g(3)"), "11");
	CHECK(everr("h(x,y) = x*y") == E_OK);
	CHECK_STR(ev("h(3,4)"), "12");
	CHECK_STR(ev("g(f(pi/2))"), "3");
	CHECK(everr("h(1)") == E_ARGS);
	// ámbito léxico: el parámetro no se confunde con variables externas
	CHECK_STR(ev("x = 100"), "100");
	CHECK_STR(ev("g(1)"), "3");
	CHECK_STR(ev("sum(g(k), k, 1, 2)"), "9");
	// referencias circulares
	CHECK(everr("p(x) = q(x)") == E_OK);       // q aún no existe: se permite
	CHECK(everr("q(x) = p(x)") == E_RECURSION);
	CHECK(everr("r(x) = r(x-1)") == E_RECURSION);
	CHECK(everr("p(2)") == E_UNDEF);
	// nombres reservados
	CHECK(everr("sin = 3") == E_NAME);
	CHECK(everr("pi = 3") == E_NAME);
	CHECK(everr("e(x) = x") == E_NAME);
	// Ans
	ev("6*7");
	CHECK_STR(ev("Ans+1"), "43");
	// redefinir una variable como función y viceversa
	CHECK(everr("a(x) = 2x") == E_OK);
	CHECK_STR(ev("a(5)"), "10");
	CHECK_STR(ev("a = 7"), "7");
	CHECK_STR(ev("a"), "7");
	CHECK(symtab_get_func(&TST, "a") == NULL);
	// derivada de función de usuario
	CHECK_STR(ev("diff(g(x), x)"), "2*x");
	CHECK(symtab_delete(&TST, "g"));
	CHECK(everr("g(1)") == E_UNDEF);
	// trabajo acotado: no bloquea
	CHECK(everr("sum(sum(sum(k*j*m, m, 1, 200), j, 1, 200), k, 1, 200)") == E_LIMIT);
	CHECK(everr("sum(k, k, 1, 1000000)") == E_LIMIT);
	th_reset();
}
