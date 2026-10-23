#include "ui/catalog.h"

#define N(a) ((int)(sizeof(a) / sizeof((a)[0])))

static const CatItem FUNC2D[] = {
	{"Representar funciones", "Hasta 6 funciones y = f(x): cursor de trazado, zoom, ajuste del eje y y evaluaci\xC3\xB3n en un x exacto.", CAT_GO_2D, 0, false},
	{"\xC3\x81rea entre dos funciones", "Intersecciones, integral con signo y \xC3\xA1rea geom\xC3\xA9trica entre f y g (o el eje x) en [a, b], con sombreado.", CAT_GO_AREA, 0, false},
	{"Resolver f(x) = 0", "Ra\xC3\xAD" "ces de una ecuaci\xC3\xB3n en una variable (exactas si es polin\xC3\xB3mica de grado <= 2).", CAT_EQ_TMPL, "cos(x) = x", false},
};

static const CatItem VECTORS[] = {
	{"Producto escalar", "dot(u, v) = suma de u_i v_i. Vectores entre corchetes: [1,2,3].", CAT_CALC_TMPL, "dot([1,2,3],[4,5,6])", false},
	{"Producto vectorial", "cross(u, v): solo para vectores de 3 componentes.", CAT_CALC_TMPL, "cross([1,0,0],[0,1,0])", false},
	{"Norma", "norm(v) = longitud del vector.", CAT_CALC_TMPL, "norm([3,4])", false},
	{"Vector unitario", "unit(v) = v / norm(v). Error si v es el vector nulo.", CAT_CALC_TMPL, "unit([3,4])", false},
	{"\xC3\x81ngulo entre vectores", "angle(u, v) en la unidad de \xC3\xA1ngulo activa (RAD/DEG).", CAT_CALC_TMPL, "angle([1,0],[1,1])", false},
	{"Gradiente", "grad(f, [x,y,z], punto): simb\xC3\xB3lico; con punto se eval\xC3\xBA" "a.", CAT_CALC_TMPL, "grad(x^2*y+z,[x,y,z],[1,2,3])", false},
	{"Divergencia", "div([P,Q,R], [x,y,z], punto).", CAT_CALC_TMPL, "div([x*y,y*z,z*x],[x,y,z],[1,1,1])", false},
	{"Rotacional", "rot([P,Q,R], [x,y,z]) (solo en 3D).", CAT_CALC_TMPL, "rot([-y,x,0],[x,y,z])", false},
};

static const CatItem COMPLEX[] = {
	{"Bin\xC3\xB3mica a polar", "topolar(z): m\xC3\xB3" "dulo y argumento (unidad de \xC3\xA1ngulo activa). Activa el modo complejo.", CAT_CALC_TMPL, "topolar(1+i)", true},
	{"Polar a bin\xC3\xB3mica", "torect(polar(r, \xCE\xB8)). Tambi\xC3\xA9n se puede escribir r\xE2\x88\xA0\xCE\xB8.", CAT_CALC_TMPL, "torect(polar(2,pi/4))", true},
	{"M\xC3\xB3" "dulo", "abs(z) = |z|.", CAT_CALC_TMPL, "abs(3+4i)", true},
	{"Argumento", "arg(z) en (-pi, pi] (o grados).", CAT_CALC_TMPL, "arg(-1+i)", true},
	{"Conjugado", "conj(z).", CAT_CALC_TMPL, "conj(2-3i)", true},
	{"Operaciones", "Suma, producto, cociente y potencias con i.", CAT_CALC_TMPL, "(1+2i)*(3-i)/(1-i)", true},
	{"Ra\xC3\xAD" "ces de un polinomio", "Grado 1 a 4, coeficientes complejos; ra\xC3\xAD" "ces con multiplicidad y verificaci\xC3\xB3n.", CAT_EQ_TMPL, "x^2+(1-i)x-i = 0", true},
};

static const CatItem CALCULUS[] = {
	{"Derivada simb\xC3\xB3lica", "diff(expr, x): derivada exacta.", CAT_CALC_TMPL, "diff(x^3*sin(x),x)", false},
	{"Derivada en un punto", "deriv(expr, x, x0): num\xC3\xA9rica con estimaci\xC3\xB3n de error.", CAT_CALC_TMPL, "deriv(sin(x)*x,x,1)", false},
	{"Integral definida", "integ(expr, x, a, b): Gauss-Kronrod adaptativo.", CAT_CALC_TMPL, "integ(x^2,x,0,3)", false},
	{"Sumatorio", "sum(expr, k, a, b).", CAT_CALC_TMPL, "sum(1/k^2,k,1,100)", false},
	{"Resolver (num\xC3\xA9rico)", "solve(expr, x, x0): ra\xC3\xADz de expr = 0 cerca de x0.", CAT_CALC_TMPL, "solve(cos(x)-x,x,1)", false},
	{"Ecuaciones y sistemas", "Ecuaci\xC3\xB3n en una variable o sistema lineal de 2 a 4 inc\xC3\xB3gnitas.", CAT_GO_EQ, 0, false},
	{"\xC3\x81rea entre funciones", "Integral con signo y \xC3\xA1rea geom\xC3\xA9trica en la gr\xC3\xA1" "fica 2D.", CAT_GO_AREA, 0, false},
};

static const CatItem SESSION[] = {
	{"Variables y funciones", "Lista de lo definido; se guarda en la tarjeta SD.", CAT_OV_VARS, 0, false},
	{"Historial", "C\xC3\xA1lculos anteriores; A los recupera.", CAT_OV_HISTORY, 0, false},
	{"Definir una variable", "nombre = valor (se guarda el valor exacto).", CAT_CALC_TMPL, "a = 3/4", false},
	{"Definir una funci\xC3\xB3n", "f(x) = expresi\xC3\xB3n; despu\xC3\xA9s f(2), diff(f(x),x)...", CAT_CALC_TMPL, "f(x) = x^2-2x", false},
	{"Definici\xC3\xB3n diferida", "A := expr se recalcula con las variables actuales (matrices simb\xC3\xB3licas).", CAT_CALC_TMPL, "B := [a,1;0,a]", false},
};

static const CatItem SETUP[] = {
	{"Ajustes", "\xC3\x81ngulo, modo complejo y formato, cifras, tolerancia, 3D...", CAT_OV_SETTINGS, 0, false},
	{"Ayuda", "Controles y sintaxis.", CAT_OV_HELP, 0, false},
};

const Category CATEGORIES[CAT_N] = {
	{"Calculadora", "1+2", "C\xC3\xA1lculo exacto (fracciones, ra\xC3\xAD" "ces, pi) y decimal, historial y variables.", CAT_GO_CALC, 0, 0},
	{"Funciones 2D", "y=f(x)", "Gr\xC3\xA1" "ficas de funciones, \xC3\xA1reas entre funciones y ra\xC3\xAD" "ces.", CAT_NONE, FUNC2D, N(FUNC2D)},
	{"Gr\xC3\xA1" "ficas 3D", "3D", "Superficies z = f(x,y) y curvas param\xC3\xA9tricas, con estereoscop\xC3\xAD" "a.", CAT_GO_3D, 0, 0},
	{"Matrices", "[A]", "Matrices A..F con celdas simb\xC3\xB3licas: operaciones, determinante, inversa, valores y vectores propios.", CAT_GO_MAT, 0, 0},
	{"Vectores", "u\xC2\xB7v", "Producto escalar y vectorial, norma, unitario, \xC3\xA1ngulo; gradiente, divergencia y rotacional.", CAT_NONE, VECTORS, N(VECTORS)},
	{"Complejos", "a+bi", "Forma bin\xC3\xB3mica y polar, conversiones y ra\xC3\xAD" "ces de polinomios complejos.", CAT_NONE, COMPLEX, N(COMPLEX)},
	{"C\xC3\xA1lculo", "d/dx", "Derivadas, integrales, sumatorios, ecuaciones y \xC3\xA1reas.", CAT_NONE, CALCULUS, N(CALCULUS)},
	{"Variables y sesi\xC3\xB3n", "x=", "Variables, funciones, definiciones diferidas e historial.", CAT_NONE, SESSION, N(SESSION)},
	{"Configuraci\xC3\xB3n", "SET", "Ajustes y ayuda.", CAT_NONE, SETUP, N(SETUP)},
};
