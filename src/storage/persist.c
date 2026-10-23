#include "storage/persist.h"
#include "core/format.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void config_default(AppConfig *c)
{
	memset(c, 0, sizeof *c);
	g3_settings_default(&c->s);
	c->prefer_exact = true;
	static const char *ex[GRAPH_SLOTS] = {"sin(x)", "cos(x)", "x^2", "1/x", "exp(-x^2)", ""};
	for (int i = 0; i < GRAPH_SLOTS; i++) {
		g3_strlcpy(c->slots[i].expr, ex[i], sizeof c->slots[i].expr);
		c->slots[i].enabled = i < 1;
		c->slots[i].color = (uint8_t)i;
	}
	view_reset(&c->view, 400, 240);
	// escena 3D de ejemplo: una superficie activa, una curva y otra superficie inactivas
	static const struct { uint8_t type; bool on; const char *e[3]; double t0, t1; } ex3[OBJ3D_MAX] = {
		{OBJ_SURFACE, true, {"sin(sqrt(x^2+y^2))", "", ""}, 0, 1},
		{OBJ_CURVE, false, {"4cos(t)", "4sin(t)", "t/4"}, 0, 12.566370614359172},
		{OBJ_SURFACE, false, {"x*y/12", "", ""}, 0, 1},
		{OBJ_CURVE, false, {"t", "0", "sin(t)"}, -6, 6},
	};
	for (int i = 0; i < OBJ3D_MAX; i++) {
		c->obj[i].type = ex3[i].type;
		c->obj[i].enabled = ex3[i].on;
		c->obj[i].color = (uint8_t)i;
		for (int k = 0; k < 3; k++) g3_strlcpy(c->obj[i].e[k], ex3[i].e[k], OBJ3D_EXPR);
		c->obj[i].t0 = ex3[i].t0;
		c->obj[i].t1 = ex3[i].t1;
	}
	c->stereo_depth = 0.6f;
	c->dom.xmin = -6; c->dom.xmax = 6; c->dom.ymin = -6; c->dom.ymax = 6;
	c->mesh_n = 32;
	c->stereo = false;
	c->zscale = 0.6f;
	c->eq_lo = -10;
	c->eq_hi = 10;
}

// Formato: "clave=valor" por línea; '#' comentario.
bool config_save(const AppConfig *c, const char *path)
{
	FILE *f = fopen(path, "w");
	if (!f) return false;
	fprintf(f, "# Graph3DS configuracion v1\n");
	fprintf(f, "angle=%s\n", c->s.angle == ANG_DEG ? "deg" : "rad");
	fprintf(f, "complex=%d\n", c->s.complex_mode);
	fprintf(f, "cfmt=%s\n", c->s.cfmt == CPLX_POLAR ? "polar" : c->s.cfmt == CPLX_AUTO ? "auto" : "rect");
	fprintf(f, "digits=%d\n", c->s.digits);
	fprintf(f, "tol=%.17g\n", c->s.tol);
	fprintf(f, "maxiter=%d\n", c->s.max_iter);
	fprintf(f, "exact=%d\n", c->prefer_exact);
	for (int i = 0; i < GRAPH_SLOTS; i++) {
		fprintf(f, "y%d.on=%d\n", i + 1, c->slots[i].enabled);
		fprintf(f, "y%d.color=%d\n", i + 1, c->slots[i].color);
		fprintf(f, "y%d.style=%d\n", i + 1, c->slots[i].style);
		fprintf(f, "y%d.expr=%s\n", i + 1, c->slots[i].expr);
	}
	fprintf(f, "view=%.17g,%.17g,%.17g,%.17g\n", c->view.xmin, c->view.xmax, c->view.ymin, c->view.ymax);
	for (int i = 0; i < OBJ3D_MAX; i++) {
		const Obj3D *o = &c->obj[i];
		fprintf(f, "obj%d.type=%s\n", i + 1, o->type == OBJ_CURVE ? "curve" : "surface");
		fprintf(f, "obj%d.on=%d\n", i + 1, o->enabled);
		fprintf(f, "obj%d.color=%d\n", i + 1, o->color);
		for (int k = 0; k < 3; k++) fprintf(f, "obj%d.e%d=%s\n", i + 1, k + 1, o->e[k]);
		fprintf(f, "obj%d.t=%.17g,%.17g\n", i + 1, o->t0, o->t1);
	}
	fprintf(f, "stereo.depth=%g\n", (double)c->stereo_depth);
	fprintf(f, "surf.dom=%.17g,%.17g,%.17g,%.17g\n", c->dom.xmin, c->dom.xmax, c->dom.ymin, c->dom.ymax);
	fprintf(f, "surf.n=%d\n", c->mesh_n);
	fprintf(f, "surf.zscale=%g\n", (double)c->zscale);
	fprintf(f, "stereo=%d\n", c->stereo);
	fprintf(f, "surf.render=%s\n", c->render_cpu ? "cpu" : "gpu");
	fprintf(f, "debug=%d\n", c->debug_log);
	fprintf(f, "surf.quality=%d\n", c->quality);
	fprintf(f, "eq.range=%d,%d\n", c->eq_lo, c->eq_hi);
	bool ok = !ferror(f);
	if (fclose(f) != 0) ok = false;
	return ok;
}

static bool four(const char *v, double *a, double *b, double *c, double *d)
{
	return sscanf(v, "%lf,%lf,%lf,%lf", a, b, c, d) == 4;
}

bool config_load(AppConfig *c, const char *path)
{
	FILE *f = fopen(path, "r");
	if (!f) return false;
	static char line[G3_EXPR_MAX + 64];
	while (fgets(line, sizeof line, f)) {
		if (line[0] == '#') continue;
		char *nl = strpbrk(line, "\r\n");
		if (nl) *nl = 0;
		char *eq = strchr(line, '=');
		if (!eq) continue;
		*eq = 0;
		const char *k = line, *v = eq + 1;
		int iv = atoi(v);
		if (!strcmp(k, "angle")) c->s.angle = !strcmp(v, "deg") ? ANG_DEG : ANG_RAD;
		else if (!strcmp(k, "complex")) c->s.complex_mode = iv != 0;
		else if (!strcmp(k, "cfmt")) c->s.cfmt = !strcmp(v, "polar") ? CPLX_POLAR : !strcmp(v, "auto") ? CPLX_AUTO : CPLX_RECT;
		else if (!strcmp(k, "digits")) { if (iv >= 4 && iv <= 15) c->s.digits = iv; }
		else if (!strcmp(k, "tol")) { double t = atof(v); if (t >= 1e-15 && t <= 1e-3) c->s.tol = t; }
		else if (!strcmp(k, "maxiter")) { if (iv >= 10 && iv <= 1000) c->s.max_iter = iv; }
		else if (!strcmp(k, "exact")) c->prefer_exact = iv != 0;
		else if (k[0] == 'y' && k[1] >= '1' && k[1] < '1' + GRAPH_SLOTS && k[2] == '.') {
			GraphSlot *g = &c->slots[k[1] - '1'];
			const char *sub = k + 3;
			if (!strcmp(sub, "on")) g->enabled = iv != 0;
			else if (!strcmp(sub, "color")) g->color = (uint8_t)(iv & 7);
			else if (!strcmp(sub, "style")) g->style = (uint8_t)(iv % 3);
			else if (!strcmp(sub, "expr")) g3_strlcpy(g->expr, v, sizeof g->expr);
		}
		else if (!strcmp(k, "view")) {
			View2D vw;
			if (four(v, &vw.xmin, &vw.xmax, &vw.ymin, &vw.ymax) && view_valid(&vw)) c->view = vw;
		}
		// formato 0.1.x: una sola superficie -> objeto 1
		else if (!strcmp(k, "surf.expr")) { c->obj[0].type = OBJ_SURFACE; g3_strlcpy(c->obj[0].e[0], v, OBJ3D_EXPR); }
		else if (!strncmp(k, "obj", 3) && k[3] >= '1' && k[3] < '1' + OBJ3D_MAX && k[4] == '.') {
			Obj3D *o = &c->obj[k[3] - '1'];
			const char *sub = k + 5;
			if (!strcmp(sub, "type")) o->type = !strcmp(v, "curve") ? OBJ_CURVE : OBJ_SURFACE;
			else if (!strcmp(sub, "on")) o->enabled = iv != 0;
			else if (!strcmp(sub, "color")) o->color = (uint8_t)(iv & 7);
			else if (sub[0] == 'e' && sub[1] >= '1' && sub[1] <= '3' && !sub[2]) g3_strlcpy(o->e[sub[1] - '1'], v, OBJ3D_EXPR);
			else if (!strcmp(sub, "t")) {
				double a, b;
				if (sscanf(v, "%lf,%lf", &a, &b) == 2 && a < b && b - a < 1e6) { o->t0 = a; o->t1 = b; }
			}
		}
		else if (!strcmp(k, "stereo.depth")) { float d = (float)atof(v); if (d >= 0.2f && d <= 1.0f) c->stereo_depth = d; }
		else if (!strcmp(k, "surf.dom")) {
			SurfDomain d;
			if (four(v, &d.xmin, &d.xmax, &d.ymin, &d.ymax) && d.xmax > d.xmin && d.ymax > d.ymin) c->dom = d;
		}
		else if (!strcmp(k, "surf.n")) { if (iv >= SURF_MIN_N && iv <= SURF_MAX_N) c->mesh_n = iv; }
		else if (!strcmp(k, "surf.zscale")) { float z = (float)atof(v); if (z > 0.05f && z <= 2) c->zscale = z; }
		else if (!strcmp(k, "stereo")) c->stereo = iv != 0;
		else if (!strcmp(k, "surf.render")) c->render_cpu = !strcmp(v, "cpu");
		else if (!strcmp(k, "debug")) c->debug_log = iv != 0;
		else if (!strcmp(k, "surf.quality")) { if (iv >= 0 && iv <= 2) c->quality = iv; }
		else if (!strcmp(k, "eq.range")) {
			int a, b;
			if (sscanf(v, "%d,%d", &a, &b) == 2 && a < b) { c->eq_lo = a; c->eq_hi = b; }
		}
	}
	fclose(f);
	return true;
}

void value_store_string(const Value *v, char *buf, size_t n)
{
	if (v->kind == VAL_NUM) { fmt_num_store(&v->n, buf, n); return; }
	if (v->kind != VAL_MAT) { if (n) buf[0] = 0; return; }
	size_t L = 0;
	char el[96];
	L += (size_t)snprintf(buf + L, n - L, "[");
	for (int r = 0; r < v->m->rows && L < n; r++)
		for (int c = 0; c < v->m->cols && L < n; c++) {
			fmt_num_store(mat_cat(v->m, r, c), el, sizeof el);
			L += (size_t)snprintf(buf + L, n - L, "%s%s", c ? "," : (r ? ";" : ""), el);
		}
	if (L < n) snprintf(buf + L, n - L, "]");
}

bool defs_save(const SymTable *st, const char *path)
{
	FILE *f = fopen(path, "w");
	if (!f) return false;
	static char buf[4096];
	fprintf(f, "# Graph3DS definiciones v1\n");
	for (int i = 0; i < G3_MAX_VARS; i++) {
		const UVar *v = &st->vars[i];
		if (!v->used) continue;
		value_store_string(&v->v, buf, sizeof buf);
		fprintf(f, "%s = %s\n", v->name, buf);
	}
	for (int i = 0; i < G3_MAX_FUNCS; i++) {
		const UFunc *fn = &st->funcs[i];
		if (!fn->used) continue;
		const char *body = fn->body_src;
		while (*body == ' ') body++;
		if (fn->np == 0) { fprintf(f, "%s := %s\n", fn->name, body); continue; }   // diferida
		fprintf(f, "%s(", fn->name);
		for (int p = 0; p < fn->np; p++) fprintf(f, "%s%s", p ? "," : "", fn->params[p]);
		fprintf(f, ") = %s\n", body);
	}
	bool ok = !ferror(f);
	if (fclose(f) != 0) ok = false;
	return ok;
}

int defs_load(SymTable *st, const G3Settings *s, const char *path, int *loaded)
{
	FILE *f = fopen(path, "r");
	if (loaded) *loaded = 0;
	if (!f) return 0;
	static char line[4096];
	static uint8_t abuf[128 * 1024];
	int errors = 0;
	// los ajustes de evaluación al cargar: radianes no afectan (valores ya calculados)
	while (fgets(line, sizeof line, f)) {
		char *nl = strpbrk(line, "\r\n");
		if (nl) *nl = 0;
		if (!line[0] || line[0] == '#') continue;
		Arena a;
		arena_init(&a, abuf, sizeof abuf);
		CalcResult r;
		calc_execute(line, s, st, &a, &r);
		if (r.err || (r.kind != ST_ASSIGN && r.kind != ST_FUNCDEF)) errors++;
		else if (loaded) (*loaded)++;
	}
	fclose(f);
	st->dirty = false;
	return errors;
}
