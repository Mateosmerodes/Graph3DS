// Pruebas de la fase 6: curvas paramétricas 3D, caja común de la escena y
// configuración de la escena (objetos, migración del formato 0.1.x).
#include "test.h"
#include "helpers.h"
#include "graph3d/curve.h"
#include "storage/persist.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const char *const TV[] = {"t"};
static FxProg PX, PY, PZ;
static CurveData CD;
static SurfVertex TRIS[(CURVE_MAX_PTS - 1) * 12];

static bool compile3(const char *x, const char *y, const char *z)
{
	char msg[64];
	return fx_compile(&PX, x, 1, TV, &TS, &TST, msg, sizeof msg) == E_OK &&
	       fx_compile(&PY, y, 1, TV, &TS, &TST, msg, sizeof msg) == E_OK &&
	       fx_compile(&PZ, z, 1, TV, &TS, &TST, msg, sizeof msg) == E_OK;
}

static Box3 empty_box(void)
{
	Box3 b = {INFINITY, -INFINITY, INFINITY, -INFINITY, INFINITY, -INFINITY};
	return b;
}

static const char *tmp_path6(const char *name)
{
	static char p[512];
	const char *t = getenv("TEMP");
	snprintf(p, sizeof p, "%s/%s", t ? t : ".", name);
	return p;
}

void test_curves(void)
{
	SUITE("graficas 3D: curvas parametricas");
	th_reset();
	// hélice: muestreo uniforme, extremos exactos
	CHECK(compile3("cos(t)", "sin(t)", "t/5"));
	CHECK(curve_sample(&PX, &PY, &PZ, 0, 4 * M_PI, 101, &CD) == 101);
	CHECK(CD.n == 101 && CD.undefined == 0);
	CHECK_NEAR(CD.x[0], 1, 1e-6);
	CHECK_NEAR(CD.z[100], 4 * M_PI / 5, 1e-5);
	CHECK_NEAR(CD.y[25], sin(M_PI), 1e-6);
	// límites del número de puntos
	CHECK(curve_sample(&PX, &PY, &PZ, 0, 1, 1, &CD) == 2);
	CHECK(curve_sample(&PX, &PY, &PZ, 0, 1, 100000, &CD) == CURVE_MAX_PTS);
	// caja de la escena a partir de la curva
	curve_sample(&PX, &PY, &PZ, 0, 4 * M_PI, 201, &CD);
	Box3 b = empty_box();
	CHECK(!curve_extend_box(&CD, &b, true, true));
	CHECK_NEAR(b.x0, -1, 1e-3);
	CHECK_NEAR(b.x1, 1, 1e-6);
	CHECK_NEAR(b.z0, 0, 1e-9);
	CHECK_NEAR(b.z1, 4 * M_PI / 5, 1e-5);
	// solo z: x/y no cambian
	Box3 b2 = {-6, 6, -6, 6, -1, 1};
	curve_extend_box(&CD, &b2, false, true);
	CHECK(b2.x0 == -6 && b2.x1 == 6 && b2.z0 == -1);
	CHECK_NEAR(b2.z1, 4 * M_PI / 5, 1e-5);
	// cintas: 12 vértices por segmento (dos quads cruzados), sin cortes
	float rgb[3] = {1, 0.5f, 0};
	box_fix(&b);
	int br = -1;
	int nv = curve_build(&CD, &b, 0.6f, rgb, 0.02f, TRIS, (int)(sizeof TRIS / sizeof TRIS[0]), &br);
	CHECK(nv == 200 * 12 && br == 0);
	bool inside = true;
	for (int i = 0; i < nv; i++)
		if (fabsf(TRIS[i].x) > 1.1f || fabsf(TRIS[i].y) > 1.1f || fabsf(TRIS[i].z) > 0.7f) inside = false;
	CHECK(inside);
	// límite de vértices de salida
	CHECK(curve_build(&CD, &b, 0.6f, rgb, 0.02f, TRIS, 30, &br) <= 30);

	SUITE("graficas 3D: curvas con puntos no definidos y asintotas");
	// sqrt(t) no definida para t < 0: la parte definida se dibuja
	CHECK(compile3("t", "sqrt(t)", "0"));
	CHECK(curve_sample(&PX, &PY, &PZ, -1, 1, 21, &CD) == 11);
	CHECK(CD.undefined == 10 && !CD.ok[0] && CD.ok[10] && CD.ok[20]);
	b = empty_box();
	curve_extend_box(&CD, &b, true, true);
	CHECK_NEAR(b.x0, 0, 1e-9);
	box_fix(&b);
	CHECK(b.z1 > b.z0);                           // caja no degenerada (z constante)
	nv = curve_build(&CD, &b, 0.6f, rgb, 0.02f, TRIS, (int)(sizeof TRIS / sizeof TRIS[0]), &br);
	CHECK(nv > 0 && nv <= 10 * 12);
	// 1/t: valores extremos aislados se recortan y la curva se corta en la asíntota
	CHECK(compile3("t", "0", "1/t"));
	curve_sample(&PX, &PY, &PZ, -1, 1, 300, &CD);
	b = empty_box();
	CHECK(curve_extend_box(&CD, &b, true, true));
	CHECK(b.z1 < 100 && b.z0 > -100 && b.z1 > 9);
	box_fix(&b);
	curve_build(&CD, &b, 0.6f, rgb, 0.02f, TRIS, (int)(sizeof TRIS / sizeof TRIS[0]), &br);
	CHECK(br >= 1);                               // corte en t = 0
	// tan(t) en [-3,3]: picos moderados (|z| < 100), no se recorta
	CHECK(compile3("t", "0", "tan(t)"));
	curve_sample(&PX, &PY, &PZ, -3, 3, 301, &CD);
	b = empty_box();
	CHECK(!curve_extend_box(&CD, &b, true, true));
	// curva totalmente indefinida
	CHECK(compile3("ln(-1-t^2)", "0", "0"));
	CHECK(curve_sample(&PX, &PY, &PZ, 0, 1, 50, &CD) == 0);
	b = empty_box();
	curve_extend_box(&CD, &b, true, true);
	CHECK(!(b.x0 <= b.x1));                       // caja sin ampliar
	box_fix(&b);
	CHECK(b.x0 == -1 && b.x1 == 1);
	CHECK(curve_build(&CD, &b, 0.6f, rgb, 0.02f, TRIS, (int)(sizeof TRIS / sizeof TRIS[0]), &br) == 0);
	// box_map: esquinas de la caja
	Box3 m = {0, 10, -5, 5, 2, 4};
	float p[3];
	box_map(&m, 0.5f, 0, -5, 2, p);
	CHECK_NEAR(p[0], -1, 1e-6); CHECK_NEAR(p[1], -1, 1e-6); CHECK_NEAR(p[2], -0.5, 1e-6);
	box_map(&m, 0.5f, 10, 5, 4, p);
	CHECK_NEAR(p[0], 1, 1e-6); CHECK_NEAR(p[1], 1, 1e-6); CHECK_NEAR(p[2], 0.5, 1e-6);

	SUITE("graficas 3D: configuracion de la escena");
	AppConfig c, c2;
	config_default(&c);
	CHECK(c.obj[0].enabled && c.obj[0].type == OBJ_SURFACE);
	CHECK(c.obj[1].type == OBJ_CURVE && !c.obj[1].enabled);
	CHECK(c.stereo_depth > 0.2f && c.stereo_depth <= 1.0f);
	c.obj[2].type = OBJ_CURVE;
	c.obj[2].enabled = true;
	c.obj[2].color = 5;
	g3_strlcpy(c.obj[2].e[0], "cos(3t)", OBJ3D_EXPR);
	g3_strlcpy(c.obj[2].e[1], "sin(2t)", OBJ3D_EXPR);
	g3_strlcpy(c.obj[2].e[2], "t^2/10", OBJ3D_EXPR);
	c.obj[2].t0 = -M_PI;
	c.obj[2].t1 = 2.5;
	c.stereo_depth = 0.3f;
	const char *cp = tmp_path6("g3_cfg6_test.txt");
	CHECK(config_save(&c, cp));
	config_default(&c2);
	CHECK(config_load(&c2, cp));
	CHECK(c2.obj[2].type == OBJ_CURVE && c2.obj[2].enabled && c2.obj[2].color == 5);
	CHECK_STR(c2.obj[2].e[0], "cos(3t)");
	CHECK_STR(c2.obj[2].e[2], "t^2/10");
	CHECK(c2.obj[2].t0 == -M_PI && c2.obj[2].t1 == 2.5);      // 17 cifras: exacto
	CHECK_NEAR(c2.stereo_depth, 0.3, 1e-6);
	// archivo del formato 0.1.x: surf.expr pasa al objeto 1
	FILE *f = fopen(cp, "w");
	fprintf(f, "surf.expr=x^3-y\nsurf.n=40\n");
	fclose(f);
	config_default(&c2);
	CHECK(config_load(&c2, cp));
	CHECK_STR(c2.obj[0].e[0], "x^3-y");
	CHECK(c2.obj[0].type == OBJ_SURFACE && c2.obj[0].enabled && c2.mesh_n == 40);
	// valores no válidos: se ignoran
	f = fopen(cp, "w");
	fprintf(f, "obj2.t=5,1\nobj9.on=1\nobj1.color=200\nstereo.depth=7\nobj3.e4=x\n");
	fclose(f);
	config_default(&c2);
	CHECK(config_load(&c2, cp));
	CHECK(c2.obj[1].t0 == c.obj[1].t0 && c2.obj[1].t1 == c.obj[1].t1);
	CHECK(c2.obj[0].color < 8);
	CHECK_NEAR(c2.stereo_depth, 0.6, 1e-6);
	remove(cp);
}
