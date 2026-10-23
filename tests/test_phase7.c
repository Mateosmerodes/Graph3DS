// Pruebas de la fase 7: intersecciones y áreas entre funciones 2D.
#include "test.h"
#include "helpers.h"
#include "math/area.h"
#include "core/fexpr.h"
#include <math.h>
#include <stdio.h>

static const char *const XV[] = {"x"};
static FxProg PF, PG;

static bool comp(FxProg *p, const char *src)
{
	char msg[64];
	return fx_compile(p, src, 1, XV, &TS, &TST, msg, sizeof msg) == E_OK;
}

static bool has_x(const AreaResult *r, double x, double tol)
{
	for (int i = 0; i < r->nx; i++) if (fabs(r->xs[i] - x) <= tol) return true;
	return false;
}

void test_area(void)
{
	SUITE("2D: areas entre funciones");
	th_reset();
	AreaResult r;
	// x^2 y x en [0,1]: f - g <= 0, integral -1/6, área 1/6
	CHECK(comp(&PF, "x^2") && comp(&PG, "x"));
	CHECK(area_between(area_fx, &PF, area_fx, &PG, 0, 1, 1e-12, &r) == E_OK);
	CHECK_NEAR(r.integral, -1.0 / 6, 1e-12);
	CHECK_NEAR(r.area, 1.0 / 6, 1e-12);
	CHECK(r.flags == 0 && r.pieces >= 1);
	// límites invertidos: el área no cambia, la integral cambia de signo
	CHECK(area_between(area_fx, &PF, area_fx, &PG, 1, 0, 1e-12, &r) == E_OK);
	CHECK_NEAR(r.integral, 1.0 / 6, 1e-12);
	CHECK_NEAR(r.area, 1.0 / 6, 1e-12);
	CHECK(r.a == 0 && r.b == 1);
	// en [-1, 2] se cruzan en 0 y 1: área = 5/6 + 1/6 + 5/6
	CHECK(area_between(area_fx, &PF, area_fx, &PG, -1, 2, 1e-12, &r) == E_OK);
	CHECK(r.nx == 2 && has_x(&r, 0, 1e-12) && has_x(&r, 1, 1e-12));
	CHECK(r.pieces == 3);
	CHECK_NEAR(r.integral, (8.0 / 3 - 2) - (-1.0 / 3 - 0.5), 1e-11);   // ∫x^2-x = [x^3/3-x^2/2]
	CHECK_NEAR(r.area, 5.0 / 6 + 1.0 / 6 + 5.0 / 6, 1e-11);
	// intersecciones solas
	double xs[8];
	unsigned fl;
	G3Err e;
	CHECK(area_intersections(area_fx, &PF, area_fx, &PG, -5, 5, xs, 8, &fl, &e) == 2 && e == E_OK);
	CHECK_NEAR(xs[0], 0, 1e-12);
	CHECK_NEAR(xs[1], 1, 1e-12);

	SUITE("2D: area bajo una curva (eje x)");
	// sin(x) en [0, 2pi]: integral 0, área 4, corte en pi
	CHECK(comp(&PF, "sin(x)"));
	CHECK(area_between(area_fx, &PF, NULL, NULL, 0, 2 * M_PI, 1e-12, &r) == E_OK);
	CHECK_NEAR(r.integral, 0, 1e-11);
	CHECK_NEAR(r.area, 4, 1e-11);
	CHECK(has_x(&r, M_PI, 1e-12));
	// raíz doble (sin cambio de signo): x^2 en [-1,1]
	CHECK(comp(&PF, "x^2"));
	CHECK(area_between(area_fx, &PF, NULL, NULL, -1, 1, 1e-12, &r) == E_OK);
	CHECK_NEAR(r.area, 2.0 / 3, 1e-12);
	CHECK_NEAR(r.integral, 2.0 / 3, 1e-12);
	CHECK(has_x(&r, 0, 1e-6));
	// dos raíces muy próximas (no las separa el muestreo): el área sigue siendo ∫|h|
	CHECK(comp(&PF, "(x-0.5)*(x-0.5001)"));
	CHECK(area_between(area_fx, &PF, NULL, NULL, 0, 1, 1e-12, &r) == E_OK);
	double exact_int = 1.0 / 3 - 1.0001 / 2 + 0.5 * 0.5001;   // ∫x^2 - 1.0001x + 0.25005
	CHECK_NEAR(r.integral, exact_int, 1e-11);
	CHECK_NEAR(r.area, exact_int + 2 * pow(1e-4, 3) / 6, 1e-9);
	CHECK(r.area >= fabs(r.integral) - 1e-12);

	SUITE("2D: areas en casos limite");
	// funciones iguales: área 0, infinitos puntos comunes
	CHECK(comp(&PF, "x+1") && comp(&PG, "1+x"));
	CHECK(area_between(area_fx, &PF, area_fx, &PG, 0, 3, 1e-12, &r) == E_OK);
	CHECK_NEAR(r.area, 0, 1e-15);
	CHECK(r.flags & AREA_EQUAL);
	// no definida en parte del intervalo
	CHECK(comp(&PF, "sqrt(x)"));
	CHECK(area_between(area_fx, &PF, NULL, NULL, -1, 1, 1e-12, &r) != E_OK && r.why);
	// polo: 1/x en [-1, 1] no converge / no definida; nunca un valor falso
	CHECK(comp(&PF, "1/x"));
	CHECK(area_between(area_fx, &PF, NULL, NULL, -1, 1, 1e-10, &r) != E_OK && r.why);
	CHECK(r.flags & AREA_POLE);
	CHECK(r.nx == 0);                             // el polo no es una intersección
	// singularidad integrable: 1/sqrt(x) en [0,1] -> 2 (marcada si no alcanza la tolerancia)
	CHECK(comp(&PF, "1/sqrt(x)"));
	e = area_between(area_fx, &PF, NULL, NULL, 0, 1, 1e-8, &r);
	CHECK(e != E_OK || fabs(r.area - 2) < 1e-3);
	// singularidad evitable: sin(x)/x en [-1,1] = 2 Si(1)
	CHECK(comp(&PF, "sin(x)/x"));
	CHECK(area_between(area_fx, &PF, NULL, NULL, -1, 1, 1e-12, &r) == E_OK);
	CHECK_NEAR(r.integral, 1.8921661407343662, 1e-10);
	CHECK(!(r.flags & AREA_POLE));
	// no definida en un tramo: no es un polo
	CHECK(comp(&PF, "sqrt(x)"));
	CHECK(area_between(area_fx, &PF, NULL, NULL, -1, 1, 1e-12, &r) != E_OK);
	CHECK(!(r.flags & AREA_POLE));
	// a == b
	CHECK(area_between(area_fx, &PF, NULL, NULL, 0.5, 0.5, 1e-12, &r) == E_OK && r.area == 0);
	// límites no finitos
	CHECK(area_between(area_fx, &PF, NULL, NULL, 0, INFINITY, 1e-12, &r) == E_DOMAIN);
	// muchas intersecciones: sin(50x) en [0, 10]
	CHECK(comp(&PF, "sin(50x)"));
	e = area_between(area_fx, &PF, NULL, NULL, 0, 10, 1e-10, &r);
	CHECK(e == E_OK);
	if (e == E_OK) {
		CHECK(r.flags & AREA_MANY_X);
		// exacto: (1/50) * (2*159 + 1 - cos(500 - 159pi)), 159 arcos completos
		CHECK_NEAR(r.area, (2.0 * 159 + 1 - cos(500 - 159 * M_PI)) / 50, 1e-8);
		CHECK_NEAR(r.integral, (1 - cos(500.0)) / 50, 1e-9);
	}
}

#include "ui/catalog.h"
#include "math/equation.h"

static uint8_t cat_buf[256 * 1024];

void test_catalog(void)
{
	Arena ar;
	SUITE("inicio: catalogo de categorias");
	th_reset();
	int tmpl = 0;
	for (int c = 0; c < CAT_N; c++) {
		const Category *k = &CATEGORIES[c];
		CHECK(k->name && k->icon && k->desc);
		CHECK((k->nitems > 0) != (k->act != CAT_NONE));     // o acción directa o lista
		for (int i = 0; i < k->nitems; i++) {
			const CatItem *it = &k->items[i];
			CHECK(it->label && it->desc && it->act != CAT_NONE);
			bool needs_t = it->act == CAT_CALC_TMPL || it->act == CAT_EQ_TMPL;
			CHECK(needs_t == (it->tmpl != NULL));
			if (!needs_t) continue;
			tmpl++;
			TS.complex_mode = it->complex;
			if (it->act == CAT_CALC_TMPL) {
				ev(it->tmpl);
				if (TR.err) printf("   plantilla '%s': %s\n", it->tmpl, TR.msg);
				CHECK(TR.err == E_OK);
			} else {
				EqSolution sol;
				arena_init(&ar, cat_buf, sizeof cat_buf);
				char msg[96] = "";
				G3Err e = eq_solve_text(it->tmpl, "x", -10, 10, &TS, &TST, &ar, &sol, msg, sizeof msg);
				if (e) printf("   ecuacion '%s': %s\n", it->tmpl, msg);
				CHECK(e == E_OK);
			}
		}
	}
	TS.complex_mode = false;
	CHECK(tmpl >= 20);
	// resultados de algunas plantillas
	CHECK_STR(ev("dot([1,2,3],[4,5,6])"), "32");
	CHECK_STR(ev("cross([1,0,0],[0,1,0])"), "[0,0,1]");
	CHECK_STR(ev("integ(x^2,x,0,3)"), "9");
}
