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
