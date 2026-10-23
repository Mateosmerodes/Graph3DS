// Pruebas de gráficas 2D/3D, evaluador compilado y persistencia.
#include "test.h"
#include "helpers.h"
#include "core/fexpr.h"
#include "graph2d/plot2d.h"
#include "graph3d/surface.h"
#include "storage/history.h"
#include "storage/persist.h"
#include "ui/editor.h"
#include <stdlib.h>

static FxProg P;
static PlotTrace T;
static SurfGrid G;

static G3Err comp1(const char *src, char *msg)
{
	static const char *xv[] = {"x"};
	return fx_compile(&P, src, 1, xv, &TS, &TST, msg, 96);
}

void test_graph(void)
{
	SUITE("graficas: evaluador compilado");
	th_reset();
	char msg[96];
	CHECK(comp1("sin(x)", msg) == E_OK);
	CHECK_NEAR(fx_eval(&P, 0.5, 0), sin(0.5), 1e-15);
	CHECK(comp1("x^2 - 3x + 2", msg) == E_OK);
	CHECK_NEAR(fx_eval(&P, 4, 0), 6, 1e-15);
	CHECK(comp1("1/x", msg) == E_OK);
	CHECK(isnan(fx_eval(&P, 0, 0)));            // no definido
	CHECK(comp1("sqrt(x)", msg) == E_OK);
	CHECK(isnan(fx_eval(&P, -1, 0)));
	CHECK(comp1("ln(x)", msg) == E_OK);
	CHECK(isnan(fx_eval(&P, 0, 0)));
	CHECK(comp1("exp(1000x)", msg) == E_OK);
	CHECK(isnan(fx_eval(&P, 1, 0)));            // desbordamiento -> no finito
	CHECK(comp1("x!", msg) == E_OK);
	CHECK_NEAR(fx_eval(&P, 5, 0), 120, 1e-12);
	// mismo motor que la calculadora: funciones de usuario y variables
	ev("a = 3");
	ev("f(t) = t^2 + a");
	CHECK(comp1("f(x) + 1", msg) == E_OK);
	CHECK_NEAR(fx_eval(&P, 2, 0), 8, 1e-15);
	CHECK(comp1("deriv(x^3, x, x)", msg) == E_OK);
	CHECK_NEAR(fx_eval(&P, 2, 0), 12, 1e-8);
	CHECK(comp1("integ(t, t, 0, x)", msg) == E_OK);
	CHECK_NEAR(fx_eval(&P, 2, 0), 2, 1e-9);
	CHECK(comp1("sum(k*x, k, 1, 3)", msg) == E_OK);
	CHECK_NEAR(fx_eval(&P, 2, 0), 12, 1e-12);
	// grados
	TS.angle = ANG_DEG;
	CHECK(comp1("sin(x)", msg) == E_OK);
	CHECK_NEAR(fx_eval(&P, 30, 0), 0.5, 1e-12);
	TS.angle = ANG_RAD;
	// errores de compilación sin bloquear
	CHECK(comp1("sin(", msg) == E_SYNTAX);
	CHECK(comp1("[1,2]", msg) == E_TYPE);
	CHECK(comp1("x + i", msg) == E_TYPE);
	CHECK(comp1("zz + 1", msg) == E_UNDEF);
	CHECK(comp1("det(x)", msg) == E_TYPE);
	CHECK(fx_eval(&P, 1, 0) != fx_eval(&P, 1, 0));  // programa vacío -> NaN
	ev("p(x) = q(x)");
	CHECK(comp1("p(x)", msg) == E_UNDEF);

	SUITE("graficas 2D: muestreo");
	View2D v;
	view_reset(&v, 400, 240);
	CHECK_NEAR(v.xmin, -10, 0);
	CHECK_NEAR(v.ymax, 6, 1e-12);
	comp1("sin(x)", msg);
	plot_sample(&P, &v, 400, 240, 200000, &T);
	CHECK(T.n >= 401 && !T.truncated && T.breaks == 0 && T.undefined == 0);
	int nan_count = 0;
	double maxerr = 0;
	for (int i = 0; i < T.n; i++) {
		if (isnan(T.pts[i].x)) { nan_count++; continue; }
		double x = view_wx(&v, T.pts[i].x, 400), y = view_wy(&v, T.pts[i].y, 240);
		maxerr = fmax(maxerr, fabs(y - sin(x)));
	}
	CHECK(nan_count == 0);
	CHECK(maxerr < 1e-4);    // precisión de float en coordenadas de pantalla
	// 1/x: debe haber un corte en x = 0 y ningún segmento que cruce de -inf a +inf
	comp1("1/x", msg);
	plot_sample(&P, &v, 400, 240, 200000, &T);
	CHECK(T.breaks >= 1);
	bool crosses = false;
	for (int i = 1; i < T.n; i++) {
		if (isnan(T.pts[i].x) || isnan(T.pts[i - 1].x)) continue;
		double x0 = view_wx(&v, T.pts[i - 1].x, 400), x1 = view_wx(&v, T.pts[i].x, 400);
		if (x0 < 0 && x1 > 0) crosses = true;
	}
	CHECK(!crosses);
	// tan(x): varias asíntotas
	comp1("tan(x)", msg);
	plot_sample(&P, &v, 400, 240, 200000, &T);
	CHECK(T.breaks >= 6);
	// sqrt(x): no definida para x<0, el trazo llega al borde x=0
	comp1("sqrt(x)", msg);
	plot_sample(&P, &v, 400, 240, 200000, &T);
	CHECK(T.undefined > 150 && T.defined > 150);
	double minx = 1e9;
	for (int i = 0; i < T.n; i++) if (!isnan(T.pts[i].x)) minx = fmin(minx, view_wx(&v, T.pts[i].x, 400));
	CHECK(minx < 0.06 && minx >= 0);
	// función nunca definida
	comp1("sqrt(-1-x^2)", msg);
	plot_sample(&P, &v, 400, 240, 200000, &T);
	CHECK(T.n == 0 && T.defined == 0);
	// presupuesto: una función costosa no bloquea
	comp1("integ(sin(t*x), t, 0, 50)", msg);
	plot_sample(&P, &v, 400, 240, 2000, &T);
	CHECK(T.evals <= 2100 && T.truncated);
	// floor(x): saltos
	comp1("floor(x)", msg);
	plot_sample(&P, &v, 400, 240, 200000, &T);
	CHECK(T.breaks >= 15);
	// zoom y desplazamiento
	View2D z = v;
	view_zoom(&z, 0.5, 0, 0);
	CHECK_NEAR(z.xmax, 5, 1e-12);
	view_pan_px(&z, 40, 0, 400, 240);
	CHECK_NEAR(z.xmin, -4.0, 1e-12);
	View2D bad = z;
	for (int i = 0; i < 200; i++) view_zoom(&bad, 0.1, 0, 0);
	CHECK(view_valid(&bad));                  // el zoom extremo se ignora
	CHECK_NEAR(nice_step(20, 10), 2, 0);
	CHECK_NEAR(nice_step(0.7, 7), 0.1, 1e-15);
	CHECK_NEAR(nice_step(130, 5), 20, 0);

	SUITE("graficas 3D: superficies");
	static const char *xy[] = {"x", "y"};
	CHECK(fx_compile(&P, "x^2+y^2", 2, xy, &TS, &TST, msg, sizeof msg) == E_OK);
	CHECK(P.uses_y);
	CHECK_NEAR(fx_eval(&P, 3, 4), 25, 1e-15);
	CHECK(fx_compile(&P, "xy", 2, xy, &TS, &TST, msg, sizeof msg) == E_OK);
	CHECK_NEAR(fx_eval(&P, 3, 4), 12, 1e-15);
	CHECK(fx_compile(&P, "sin(sqrt(x^2+y^2))", 2, xy, &TS, &TST, msg, sizeof msg) == E_OK);
	CHECK_NEAR(fx_eval(&P, 3, 4), sin(5.0), 1e-15);
	SurfDomain d = {-2, 2, -2, 2};
	fx_compile(&P, "x^2+y^2", 2, xy, &TS, &TST, msg, sizeof msg);
	surf_begin(&G, 17);
	int steps = 0;
	while (!surf_step(&G, &P, &d, 4)) steps++;
	CHECK(steps == 4);                        // progreso incremental por filas
	surf_analyze(&G);
	CHECK_NEAR(G.zmin, 0, 1e-6);
	CHECK_NEAR(G.zmax, 8, 1e-6);
	CHECK(G.undefined == 0 && !G.range_clipped);
	CHECK_NEAR(G.z[8 * 17 + 8], 0, 1e-7);      // centro
	static SurfVertex V[SURF_MAX_N * SURF_MAX_N];
	static uint16_t I[(SURF_MAX_N - 1) * (SURF_MAX_N - 1) * 6];
	SurfMeshInfo info;
	surf_build(&G, 0.6f, V, I, sizeof I / sizeof I[0], &info);
	CHECK(info.nverts == 17 * 17 && info.nidx == 16 * 16 * 6 && info.dropped_tris == 0);
	CHECK_NEAR(V[8 * 17 + 8].z, -0.6, 1e-6);   // mínimo abajo
	// niveles de detalle sobre los mismos vértices
	{
		static uint16_t L[(SURF_MAX_N - 1) * (SURF_MAX_N - 1) * 6];
		int dr;
		int n1 = surf_indices(&G, V, 0.6f, 1, L, sizeof L / sizeof L[0], &dr);
		CHECK(n1 == info.nidx && dr == 0);            // step 1 = malla completa
		int n2 = surf_indices(&G, V, 0.6f, 2, L, sizeof L / sizeof L[0], &dr);
		CHECK(n2 == 8 * 8 * 6 && dr == 0);
		bool even = true;
		for (int i = 0; i < n2; i++) if ((L[i] % 17) % 2 || (L[i] / 17) % 2) even = false;
		CHECK(even);                                  // solo puntos de la rejilla gruesa
		int n4 = surf_indices(&G, V, 0.6f, 4, L, sizeof L / sizeof L[0], &dr);
		CHECK(n4 == 4 * 4 * 6);
		CHECK(surf_indices(&G, V, 0.6f, 2, L, 30, &dr) == 30 && dr > 0);   // límite de índices
	}
	// valores no definidos: z = ln(x*y) no existe en dos cuadrantes
	fx_compile(&P, "ln(x*y)", 2, xy, &TS, &TST, msg, sizeof msg);
	surf_begin(&G, 16);
	while (!surf_step(&G, &P, &d, 64)) {}
	surf_analyze(&G);
	CHECK(G.undefined >= 120);
	surf_build(&G, 0.6f, V, I, sizeof I / sizeof I[0], &info);
	CHECK(info.dropped_tris > 0 && info.nidx > 0);
	bool all_def = true;
	for (int i = 0; i < info.nidx; i++) if (!isfinite(G.z[I[i]])) all_def = false;
	CHECK(all_def);          // ningún triángulo usa puntos no definidos
	// singularidad fuerte: 1/(x^2+y^2)^2 con valores extremos -> rango recortado
	fx_compile(&P, "1/(x^2+y^2)^2", 2, xy, &TS, &TST, msg, sizeof msg);
	surf_begin(&G, 17);
	while (!surf_step(&G, &P, &d, 64)) {}
	surf_analyze(&G);
	CHECK(G.undefined == 1 && G.range_clipped && G.clipped > 0);
	// superficie constante
	fx_compile(&P, "3", 2, xy, &TS, &TST, msg, sizeof msg);
	surf_begin(&G, 8);
	while (!surf_step(&G, &P, &d, 64)) {}
	surf_analyze(&G);
	CHECK(G.flat);
	// colores: negativo azulado, positivo rojizo
	float r, g, b;
	surf_color(-1, -1, 1, &r, &g, &b);
	CHECK(b > r);
	surf_color(1, -1, 1, &r, &g, &b);
	CHECK(r > b);
	th_reset();
}

static const char *tmp_path(const char *name)
{
	static char p[512];
	const char *t = getenv("TEMP");
	snprintf(p, sizeof p, "%s/%s", t ? t : ".", name);
	return p;
}

void test_storage(void)
{
	SUITE("persistencia: historial");
	static History h;
	hist_init(&h);
	hist_add(&h, "2+3", "5", "", ANG_RAD, true, false, 0);
	hist_add(&h, "1/0", "Division por cero", "", ANG_DEG, false, true, 0);
	CHECK(h.count == 2 && hist_get(&h, 1)->seq == 2 && hist_get(&h, 1)->is_error);
	for (int i = 0; i < 100; i++) hist_add(&h, "x\ty", "r", "", ANG_RAD, false, false, 1);
	CHECK(h.count == HIST_MAX);                      // límite
	CHECK(hist_get(&h, HIST_MAX - 1)->seq == 102);
	CHECK(strchr(hist_get(&h, 0)->expr, '\t') == NULL);
	CHECK(hist_delete(&h, 0) && h.count == HIST_MAX - 1);
	CHECK(!hist_delete(&h, 999));
	const char *hp = tmp_path("g3_hist_test.txt");
	CHECK(hist_save(&h, hp));
	static History h2;
	CHECK(hist_load(&h2, hp));
	CHECK(h2.count == h.count);
	CHECK(hist_get(&h2, h2.count - 1)->seq == 102 && h2.next_seq == 103);
	CHECK_STR(hist_get(&h2, 0)->expr, hist_get(&h, 0)->expr);
	hist_clear(&h2);
	CHECK(h2.count == 0 && h2.next_seq == 103);
	remove(hp);

	SUITE("persistencia: definiciones y configuracion");
	th_reset();
	ev("a = 3/4");
	ev("r2 = sqrt(2)/3");
	ev("z = 1+2i");
	ev("M = [1,1/2;pi,0.25]");
	ev("b = 1/7 + 0.1*pi");                      // aproximado
	ev("f(x) = sin(x) + a");
	ev("h(x,y) = x*y - 1");
	char before[5][128];
	snprintf(before[0], 128, "%s", ev("a"));
	snprintf(before[1], 128, "%s", ev("r2"));
	snprintf(before[2], 128, "%s", ev("M"));
	double bval = evd("b");
	const char *dp = tmp_path("g3_defs_test.txt");
	CHECK(defs_save(&TST, dp));
	symtab_clear(&TST);
	CHECK(everr("a") == E_UNDEF);
	int loaded = 0;
	CHECK(defs_load(&TST, &TS, dp, &loaded) == 0);
	CHECK(loaded == 7);
	CHECK_STR(ev("a"), before[0]);
	CHECK_STR(ev("r2"), before[1]);
	CHECK_STR(ev("M"), before[2]);
	CHECK_STR(ev("z"), "1+2i");
	CHECK(evd("b") == bval);                        // 17 cifras: valor idéntico
	CHECK_STR(ev("f(0)"), "3/4");
	CHECK_STR(ev("h(2,3)"), "5");
	// archivo con líneas dañadas: se ignoran sin abortar
	FILE *f = fopen(dp, "a");
	fprintf(f, "esto no es valido ===\nsin = 4\nq(x) = q(x)\nok = 5\n");
	fclose(f);
	symtab_clear(&TST);
	CHECK(defs_load(&TST, &TS, dp, &loaded) == 3);
	CHECK(loaded == 8);
	CHECK_STR(ev("ok"), "5");
	remove(dp);

	AppConfig c, c2;
	config_default(&c);
	c.s.angle = ANG_DEG;
	c.s.digits = 7;
	c.slots[2].enabled = true;
	g3_strlcpy(c.slots[5].expr, "x^3 - x = 2", sizeof c.slots[5].expr);
	c.view.xmin = -3.5;
	c.mesh_n = 48;
	c.stereo = true;
	const char *cp = tmp_path("g3_cfg_test.txt");
	CHECK(config_save(&c, cp));
	config_default(&c2);
	CHECK(config_load(&c2, cp));
	CHECK(c2.s.angle == ANG_DEG && c2.s.digits == 7 && c2.slots[2].enabled && c2.mesh_n == 48 && c2.stereo);
	CHECK_STR(c2.slots[5].expr, "x^3 - x = 2");
	CHECK_STR(c2.obj[0].e[0], c.obj[0].e[0]);
	CHECK(c2.obj[1].type == OBJ_CURVE && c2.obj[1].t1 == c.obj[1].t1);
	CHECK_NEAR(c2.view.xmin, -3.5, 0);
	// valores fuera de rango en el archivo: se ignoran
	f = fopen(cp, "w");
	fprintf(f, "digits=99\nsurf.n=5000\nview=1,0,0,1\nbasura\n");
	fclose(f);
	config_default(&c2);
	CHECK(config_load(&c2, cp));
	CHECK(c2.s.digits == 10 && c2.mesh_n == 32 && c2.view.xmin == -10);
	remove(cp);
	CHECK(!config_load(&c2, tmp_path("no_existe_g3.txt")));
	th_reset();
}

void test_editor(void)
{
	SUITE("editor de expresiones");
	static Editor e;
	ed_clear(&e);
	CHECK(e.len == 0 && e.cur == 0);
	ed_insert(&e, "sin(");
	ed_insert(&e, "x");
	ed_insert(&e, ")");
	CHECK_STR(e.buf, "sin(x)");
	ed_left(&e);
	ed_left(&e);
	ed_insert(&e, "2");
	CHECK_STR(e.buf, "sin(2x)");
	ed_backspace(&e);
	CHECK_STR(e.buf, "sin(x)");
	// UTF-8: el cursor y el borrado tratan "π" (2 bytes) y "√" (3 bytes) como un carácter
	ed_set(&e, "2\xCF\x80+\xE2\x88\x9A");
	CHECK(e.cur == e.len && e.len == 7);
	ed_backspace(&e);
	CHECK_STR(e.buf, "2\xCF\x80+");
	ed_left(&e);
	ed_left(&e);
	CHECK(e.cur == 1);
	ed_right(&e);
	CHECK(e.cur == 3);
	ed_home(&e);
	ed_backspace(&e);
	CHECK(e.cur == 0 && e.len == 4);
	// límite de longitud
	ed_clear(&e);
	int n = 0;
	while (ed_insert(&e, "12345678")) n++;
	CHECK(e.len <= G3_EXPR_MAX && n == G3_EXPR_MAX / 8);
	// ed_set trunca sin partir un carácter UTF-8
	char big[G3_EXPR_MAX + 8];
	memset(big, 'a', sizeof big);
	big[G3_EXPR_MAX - 1] = (char)0xCF;
	big[G3_EXPR_MAX] = (char)0x80;
	big[G3_EXPR_MAX + 1] = 0;
	ed_set(&e, big);
	CHECK(e.len == G3_EXPR_MAX - 1);
}
