// Pruebas de la fase 5: números complejos (forma polar, conversiones, casos
// límite) y vectores / cálculo vectorial.
#include "test.h"
#include "helpers.h"

void test_complex2(void)
{
	SUITE("complejos: forma polar y conversiones");
	th_reset();
	TS.complex_mode = true;
	// entrada polar r∠θ (θ en la unidad activa) y formato automático
	TS.angle = ANG_DEG;
	ev("2\xE2\x88\xA0" "90");
	CHECK(TR.err == E_OK && TR.v.kind == VAL_NUM && TR.v.cfmt == 2);
	CHECK_NEAR(TR.v.n.im, 2, 1e-12);
	CHECK_NEAR(TR.v.n.re, 0, 1e-12);
	CHECK_STR(ev("2\xE2\x88\xA0" "90"), "polar(2,90)");                     // se muestra en polar
	CHECK_STR(ev("torect(2\xE2\x88\xA0" "90)"), "2i");                       // conversión explícita
	CHECK_STR(ev("topolar(1+i)"), "polar(1.414213562,45)");
	// producto en polar: módulos se multiplican, ángulos se suman
	ev("(2\xE2\x88\xA0" "30)*(3\xE2\x88\xA0" "60)");
	CHECK(TR.v.cfmt == 2);
	CHECK_NEAR(TR.v.n.im, 6, 1e-12);
	CHECK_NEAR(TR.v.n.re, 0, 1e-12);
	// la forma rectangular sigue siendo la predeterminada
	CHECK_STR(ev("(1+2i)*(3-i)"), "5+5i");
	TS.angle = ANG_RAD;
	CHECK_STR(ev("topolar(-1)"), "polar(1,3.141592654)");      // argumento en (-pi, pi]
	CHECK_STR(ev("topolar(-i)"), "polar(1,-1.570796327)");
	// puramente reales e imaginarios, conjugado y módulo
	CHECK_STR(ev("conj(5i)"), "-5i");
	CHECK_STR(ev("abs(-3i)"), "3");
	CHECK_STR(ev("re(7)"), "7");
	CHECK_STR(ev("im(7)"), "0");
	// argumento en el origen: no definido (convención documentada)
	CHECK(everr("arg(0)") == E_DOMAIN);
	CHECK(everr("arg(0*i)") == E_DOMAIN);
	// valores cercanos a cero y magnitudes grandes
	ev("(1e-200 + 1e-200i) * (1e-200 - 1e-200i)");
	CHECK(TR.err == E_OK);                          // 2e-400: subdesbordamiento a 0, sin error
	ev("abs(1e200 + 1e200i)");
	CHECK(TR.err == E_OK);
	CHECK_NEAR(evd("abs(1e200 + 1e200i)"), 1.4142135623730951e200, 1e-12);   // hypot: sin desbordar
	ev("(1e300 + 1e300i) / (1e300 + 1e300i)");
	CHECK(TR.err == E_OK);
	CHECK_STR(ev("(1e300 + 1e300i) / (1e300 + 1e300i)"), "1");
	CHECK(everr("(1+i)/(0+0i)") == E_DIV0);
	// potencias y raíces
	CHECK_STR(ev("(1+i)^2"), "2i");
	ev("sqrt(-9)");
	CHECK_NEAR(TR.v.n.im, 3, 1e-12);
	CHECK_STR(ev("(-1)^(1/3)"), "-1");              // raíz real impar (exacta)
	ev("i^(1/2)");
	CHECK_NEAR(TR.v.n.re, sqrt(0.5), 1e-12);        // rama principal
	CHECK_NEAR(TR.v.n.im, sqrt(0.5), 1e-12);
	TS.complex_mode = false;
	th_reset();
}

void test_vectors(void)
{
	SUITE("vectores");
	th_reset();
	CHECK_STR(ev("[1,2,3] + [4,5,6]"), "[5,7,9]");
	CHECK_STR(ev("[1,2,3] - [4,5,6]"), "[-3,-3,-3]");
	CHECK_STR(ev("dot([1,2,3],[4,5,6])"), "32");
	CHECK_STR(ev("cross([1,0,0],[0,1,0])"), "[0,0,1]");
	CHECK_STR(ev("norm([3,4])"), "5");
	CHECK_STR(ev("norm([1,1,1,1])"), "2");                    // dimensión 4
	CHECK_STR(ev("unit([3,4])"), "[3/5,4/5]");
	CHECK_STR(ev("unit([1,1])"), "[sqrt(2)/2,sqrt(2)/2]");
	CHECK_STR(ev("angle([1,0],[0,1])"), "pi/2");
	CHECK_STR(ev("angle([1,0],[1,1])"), "pi/4");
	TS.angle = ANG_DEG;
	CHECK_STR(ev("angle([1,0],[-1,0])"), "180");
	TS.angle = ANG_RAD;
	CHECK_NEAR(evd("angle([1,2,3],[3,2,1])"), acos(10.0 / 14.0), 1e-12);
	CHECK(everr("unit([0,0])") == E_DIV0);
	CHECK(everr("angle([0,0],[1,1])") == E_DOMAIN);
	CHECK(everr("angle([1,0],[1,0,0])") == E_DIM);
	CHECK(everr("cross([1,2,3,4],[1,2,3,4])") == E_DIM);   // solo en 3D
	CHECK(everr("dot([1,2],[1,2,3])") == E_DIM);
	// componentes simbólicas
	CHECK(everr("u := [a,b,c]") == E_OK);
	CHECK(everr("v := [d,f,g]") == E_OK);
	CHECK_STR(ev("dot(u,v)"), "a*d+b*f+c*g");
	CHECK_STR(ev("cross(u,v)"), "[b*g-c*f,-a*g+c*d,-b*d+a*f]");
	CHECK_STR(ev("norm(u)"), "sqrt(a^2+b^2+c^2)");
	CHECK_STR(ev("dot(cross(u,v),u)"), "0");                // identidad exacta

	SUITE("calculo vectorial");
	// gradiente
	CHECK_STR(ev("grad(x^2*y + z, [x,y,z])"), "[2*x*y,x^2,1]");
	CHECK_STR(ev("grad(x^2*y + z, [x,y,z], [1,2,3])"), "[4,1,1]");
	CHECK_STR(ev("grad(sin(x)*y, [x,y])"), "[cos(x)*y,sin(x)]");
	// divergencia y rotacional
	CHECK_STR(ev("div([x^2, x*y, z], [x,y,z])"), "3*x+1");
	CHECK_STR(ev("div([x^2, x*y, z], [x,y,z], [1,1,1])"), "4");
	CHECK_STR(ev("rot([-y, x, 0], [x,y,z])"), "[0,0,2]");
	CHECK_STR(ev("rot([y*z, x*z, x*y], [x,y,z])"), "[0,0,0]");   // campo conservativo
	CHECK_STR(ev("div(rot([x*y, y*z, z*x], [x,y,z]), [x,y,z])"), "0");   // div(rot F) = 0
	CHECK_STR(ev("rot(grad(x*y*z, [x,y,z]), [x,y,z])"), "[0,0,0]");      // rot(grad f) = 0
	// las variables de coordenadas son símbolos aunque tengan valor global
	ev("x = 5");
	CHECK_STR(ev("grad(x^2, [x])"), "[2*x]");
	CHECK_STR(ev("grad(x^2, x, 3)"), "[6]");
	// validaciones de tipo
	CHECK(everr("grad([x,y], [x,y])") == E_TYPE);            // grad requiere escalar
	CHECK(everr("div(x*y, [x,y])") == E_TYPE);               // div requiere campo
	CHECK(everr("div([x,y,z], [x,y])") == E_DIM);
	CHECK(everr("rot([x,y], [x,y])") == E_DIM);              // rot requiere 3D
	CHECK(everr("grad(x, [x,x])") == E_ARGS);
	CHECK(everr("grad(x, [1,2])") == E_ARGS);
	CHECK(everr("grad(x*y, [x,y], [1,2,3])") == E_DIM);
	// sin derivada simbólica: numérica en un punto (marcada como aproximada)
	CHECK(everr("grad(floor(x)*y, [x,y])") == E_TYPE);
	ev("grad(x*abs(y), [x,y], [2,3])");
	CHECK(TR.err == E_OK);
	CHECK_STR(ev("grad(x*abs(y), [x,y], [2,3])"), "[3,2]");    // abs: sign(y)*... simbólica
	ev("grad(floor(x) + y^2, [x,y], [0.5, 2])");
	CHECK(TR.err == E_OK && TR.numeric && !TR.exact);
	th_reset();
}
