// Modo gráfica 3D: escena con varias superficies z = f(x,y) y curvas paramétricas
// (x(t), y(t), z(t)) con citro3d, en una caja común.
#include "ui/app.h"
#include "ui/theme.h"
#include "platform/gfx.h"
#include "graph3d/render3d.h"
#include "graph3d/curve.h"
#include "core/format.h"
#include "platform/dbglog.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define MAX_IDX ((SURF_MAX_N - 1) * (SURF_MAX_N - 1) * 6)
#define PREVIEW_N 12            // vista previa inmediata al cambiar la escena
#define LOD_TARGET 16           // puntos por lado de la malla reducida
#define GPU_BUDGET_MS 22.0f     // presupuesto de GPU para la malla completa (~30 FPS con margen)
#define MOVING_HOLD 12          // fotogramas con malla reducida tras mover la cámara
#define CURVE_W 0.018f          // semiancho de las cintas de las curvas (caja [-1,1])
#define WIRE_LINES 9000         // líneas por fotograma del modo alambre (CPU)

// estado de cada objeto (no se guarda)
typedef struct {
	FxProg p[3];
	G3Err err;
	char msg[64];
	bool active;                // activado y compilado sin error
	int n;                      // puntos por lado (superficies)
	int range_full, range_lod;  // rangos del búfer de la GPU (-1 si no hay)
	SurfMeshInfo info;
	bool range_clipped;
} ObjRt;

static ObjRt rt[OBJ3D_MAX];
static SurfGrid grid[OBJ3D_MAX];
static SurfGrid pgrid[OBJ3D_MAX];
static CurveData cdata[OBJ3D_MAX];
static SurfVertex verts[OBJ3D_MAX][SURF_MAX_N * SURF_MAX_N];
static uint16_t idx[MAX_IDX];
static SurfVertex ctris[(CURVE_MAX_PTS - 1) * 12];
static Box3 box;
static const char *const XY[] = {"x", "y"};
static const char *const TV[] = {"t"};
static bool render_ok;
static float proj_x[SURF_MAX_N * SURF_MAX_N], proj_y[SURF_MAX_N * SURF_MAX_N];
static uint8_t proj_vis[SURF_MAX_N * SURF_MAX_N];
static int draw_count;   // fotogramas 3D dibujados (para el registro de diagnóstico)

// paleta de los objetos
#define PAL_N 8
static const float PAL[PAL_N][3] = {
	{1.00f, 0.55f, 0.20f}, {0.30f, 0.80f, 1.00f}, {0.45f, 0.90f, 0.40f}, {0.95f, 0.40f, 0.85f},
	{0.98f, 0.88f, 0.30f}, {0.45f, 0.55f, 1.00f}, {0.95f, 0.30f, 0.30f}, {0.92f, 0.92f, 0.92f},
};
static const char *const PAL_NAME[PAL_N] = {"naranja", "cian", "verde", "magenta", "amarillo", "azul", "rojo", "blanco"};

static u32 pal_rgb(int c, float k)
{
	const float *p = PAL[c & 7];
	return RGB((int)(p[0] * k * 255), (int)(p[1] * k * 255), (int)(p[2] * k * 255));
}

void g3_render_init(void) { render_ok = r3d_init(); }
void g3_render_exit(void) { r3d_exit(); }

void g3_invalidate(App *a)
{
	a->g3.compiled = false;
}

static int curve_points(const App *a)
{
	int n = a->cfg.mesh_n * 6;
	if (n < 80) n = 80;
	if (n > CURVE_MAX_PTS) n = CURVE_MAX_PTS;
	return n;
}

// Puntos por lado para que todas las superficies (más su malla reducida) quepan en
// el búfer de la GPU junto a las curvas.
static int surf_n_fit(int mesh_n, int nsurf, int ncurve, int curve_pts)
{
	if (nsurf <= 0) return mesh_n;
	int budget = R3D_SCENE_VERTS - ncurve * (curve_pts - 1) * 12;
	int per = budget / nsurf;
	int n = (int)sqrtf(per / 6.5f) + 1;
	if (n > mesh_n) n = mesh_n;
	if (n < SURF_MIN_N) n = SURF_MIN_N;
	return n;
}

static int lod_step_for(int n)
{
	int s = (n - 1) / (LOD_TARGET - 1);
	return s < 2 ? 1 : s;
}

// Caja común, construcción de las mallas y subida a la GPU.
static void build_scene(App *a, bool preview)
{
	Graph3DState *g = &a->g3;
	SurfGrid *gr = preview ? pgrid : grid;
	bool any_surf = g->nsurf > 0;
	box.x0 = box.y0 = box.z0 = INFINITY;
	box.x1 = box.y1 = box.z1 = -INFINITY;
	if (any_surf) {
		box.x0 = a->cfg.dom.xmin; box.x1 = a->cfg.dom.xmax;
		box.y0 = a->cfg.dom.ymin; box.y1 = a->cfg.dom.ymax;
	}
	g->undefined = 0;
	g->range_clipped = false;
	for (int i = 0; i < OBJ3D_MAX; i++) {
		if (!rt[i].active || a->cfg.obj[i].type != OBJ_SURFACE) continue;
		surf_analyze(&gr[i]);
		rt[i].range_clipped = gr[i].range_clipped;
		g->range_clipped |= gr[i].range_clipped;
		g->undefined += gr[i].undefined;
		if (gr[i].undefined < gr[i].n * gr[i].n) {
			box.z0 = fmin(box.z0, gr[i].zlo);
			box.z1 = fmax(box.z1, gr[i].zhi);
		}
	}
	g->curve_clipped = false;
	for (int i = 0; i < OBJ3D_MAX; i++) {
		if (!rt[i].active || a->cfg.obj[i].type != OBJ_CURVE) continue;
		g->curve_clipped |= curve_extend_box(&cdata[i], &box, !any_surf, true);
		g->undefined += cdata[i].undefined;
	}
	if (!(box.x0 <= box.x1)) { box.x0 = a->cfg.dom.xmin; box.x1 = a->cfg.dom.xmax; }
	if (!(box.y0 <= box.y1)) { box.y0 = a->cfg.dom.ymin; box.y1 = a->cfg.dom.ymax; }
	box_fix(&box);
	g->zlo = (float)box.z0;
	g->zhi = (float)box.z1;
	float zs = a->cfg.zscale;
	g->tris_total = g->dropped = g->breaks = 0;
	bool gpu = !a->cfg.render_cpu;
	if (gpu) r3d_scene_clear();
	g->scene_full = false;
	for (int i = 0; i < OBJ3D_MAX; i++) {
		ObjRt *o = &rt[i];
		o->range_full = o->range_lod = -1;
		if (!o->active) continue;
		const Obj3D *ob = &a->cfg.obj[i];
		if (ob->type == OBJ_SURFACE) {
			SurfGrid *sg = &gr[i];
			sg->zlo = g->zlo;
			sg->zhi = g->zhi;
			surf_build_ex(sg, zs, g->colormap ? NULL : PAL[ob->color & 7], verts[i], idx, MAX_IDX, &o->info);
			g->tris_total += (sg->n - 1) * (sg->n - 1) * 2;
			g->dropped += o->info.dropped_tris;
			if (!gpu) continue;
			o->range_full = r3d_scene_add_indexed(verts[i], o->info.nverts, idx, o->info.nidx);
			int step = preview ? 1 : lod_step_for(sg->n);
			if (step > 1) {
				int nl = surf_indices(sg, verts[i], zs, step, idx, MAX_IDX, NULL);
				o->range_lod = r3d_scene_add_indexed(verts[i], o->info.nverts, idx, nl);
			}
			if (o->range_full < 0) g->scene_full = true;
		} else {
			int br = 0;
			int nv = curve_build(&cdata[i], &box, zs, PAL[ob->color & 7], CURVE_W, ctris,
			                     (int)(sizeof ctris / sizeof ctris[0]), &br);
			g->breaks += br;
			g->tris_total += nv / 3;
			if (gpu && nv > 0) {
				o->range_full = r3d_scene_add_tris(ctris, nv);
				if (o->range_full < 0) g->scene_full = true;
			}
		}
	}
	if (gpu) r3d_scene_commit();
	if (g->scene_full && !preview) app_toast(a, "Escena demasiado grande para la GPU: faltan objetos");
	g->preview = preview;
	g->mesh_ready = true;
}

static void finish_compute(App *a)
{
	Graph3DState *g = &a->g3;
	build_scene(a, false);
	g->computing = false;
	g->built_n = a->cfg.mesh_n;
	for (int i = 0; i < OBJ3D_MAX; i++)
		if (rt[i].active && a->cfg.obj[i].type == OBJ_SURFACE) { g->built_n = rt[i].n; break; }
	g->compute_us = now_us() - g->t_start;
	dbg_log("g3: escena lista sup=%d curvas=%d tri=%d gpu=%d", g->nsurf, g->ncurve, g->tris_total, r3d_scene_used());
}

static int next_surface(App *a, int from)
{
	for (int i = from; i < OBJ3D_MAX; i++)
		if (rt[i].active && a->cfg.obj[i].type == OBJ_SURFACE) return i;
	return -1;
}

static void start_compute(App *a)
{
	Graph3DState *g = &a->g3;
	g->compiled = true;
	g->err = E_OK;
	g->msg[0] = 0;
	g->nsurf = g->ncurve = 0;
	g->over_budget = false;
	g->scene_full = false;
	g->t_start = now_us();
	for (int i = 0; i < OBJ3D_MAX; i++) {
		const Obj3D *ob = &a->cfg.obj[i];
		ObjRt *o = &rt[i];
		o->active = false;
		o->err = E_OK;
		o->msg[0] = 0;
		o->range_full = o->range_lod = -1;
		if (!ob->enabled) continue;
		int ne = ob->type == OBJ_CURVE ? 3 : 1;
		for (int k = 0; k < ne && !o->err; k++) {
			if (ob->type == OBJ_SURFACE) o->err = fx_compile(&o->p[k], ob->e[k], 2, XY, &a->cfg.s, &a->st, o->msg, sizeof o->msg);
			else o->err = fx_compile(&o->p[k], ob->e[k], 1, TV, &a->cfg.s, &a->st, o->msg, sizeof o->msg);
		}
		if (o->err) {
			if (!o->msg[0]) g3_strlcpy(o->msg, g3_err_name(o->err), sizeof o->msg);
			if (!g->err) { g->err = o->err; snprintf(g->msg, sizeof g->msg, "Objeto %d: %s", i + 1, o->msg); }
			continue;
		}
		o->active = true;
		if (ob->type == OBJ_SURFACE) g->nsurf++; else g->ncurve++;
	}
	dbg_log("g3: escena sup=%d curvas=%d malla=%d render=%s", g->nsurf, g->ncurve, a->cfg.mesh_n, a->cfg.render_cpu ? "cpu" : "gpu");
	g->colormap = g->nsurf == 1;
	int cp = curve_points(a);
	int n = surf_n_fit(a->cfg.mesh_n, g->nsurf, g->ncurve, cp);
	// curvas: baratas, se muestrean ya
	for (int i = 0; i < OBJ3D_MAX; i++) {
		if (!rt[i].active) continue;
		const Obj3D *ob = &a->cfg.obj[i];
		if (ob->type == OBJ_CURVE) curve_sample(&rt[i].p[0], &rt[i].p[1], &rt[i].p[2], ob->t0, ob->t1, cp, &cdata[i]);
		else rt[i].n = n;
	}
	g->surf_done = 0;
	g->comp_i = next_surface(a, 0);
	g->mesh_ready = false;
	g->preview = false;
	if (g->comp_i < 0) {
		// sin superficies: la escena está lista
		finish_compute(a);
		return;
	}
	// vista previa inmediata de baja resolución (solo con la GPU)
	if (!a->cfg.render_cpu && n > PREVIEW_N) {
		for (int i = 0; i < OBJ3D_MAX; i++) {
			if (!rt[i].active || a->cfg.obj[i].type != OBJ_SURFACE) continue;
			surf_begin(&pgrid[i], PREVIEW_N);
			while (!surf_step(&pgrid[i], &rt[i].p[0], &a->cfg.dom, PREVIEW_N)) {}
		}
		build_scene(a, true);
	}
	surf_begin(&grid[g->comp_i], n);
	g->computing = true;
}

// Divide "a, b, c" por las comas de primer nivel. Devuelve el número de partes.
static int split_top(const char *s, char out[3][OBJ3D_EXPR])
{
	while (*s == ' ') s++;
	size_t len = strlen(s);
	while (len && s[len - 1] == ' ') len--;
	// "(a, b, c)" completo entre paréntesis
	if (len >= 2 && s[0] == '(' && s[len - 1] == ')') {
		int d = 0;
		bool whole = true;
		for (size_t k = 0; k < len; k++) {
			if (s[k] == '(') d++;
			else if (s[k] == ')' && --d == 0 && k != len - 1) { whole = false; break; }
		}
		if (whole) { s++; len -= 2; }
	}
	int n = 0, d = 0;
	size_t st = 0;
	for (size_t k = 0; k <= len; k++) {
		char c = k < len ? s[k] : ',';
		if (c == '(' || c == '[') d++;
		else if (c == ')' || c == ']') d--;
		else if (c == ',' && d == 0) {
			if (n >= 3) return 4;
			size_t a = st, b = k;
			while (a < b && s[a] == ' ') a++;
			while (b > a && s[b - 1] == ' ') b--;
			if (b - a >= OBJ3D_EXPR) return -1;
			memcpy(out[n], s + a, b - a);
			out[n][b - a] = 0;
			n++;
			st = k + 1;
		}
	}
	return n;
}

static void on_edit_expr(App *a, const char *text, int tag)
{
	Obj3D *o = &a->cfg.obj[tag];
	if (o->type == OBJ_SURFACE) {
		const char *s = text;
		while (*s == ' ') s++;
		if ((s[0] == 'z' || s[0] == 'Z') && strchr(s, '=') && strchr(s, '=') < s + 3) s = strchr(s, '=') + 1;
		while (*s == ' ') s++;
		if (strlen(s) >= OBJ3D_EXPR) { app_toast(a, "Expresi\xC3\xB3n demasiado larga (m\xC3\xA1x. %d)", OBJ3D_EXPR - 1); return; }
		g3_strlcpy(o->e[0], s, OBJ3D_EXPR);
	} else {
		char p[3][OBJ3D_EXPR];
		int n = split_top(text, p);
		if (n != 3) {
			app_toast(a, n < 0 ? "Componente demasiado larga" : "Usa: x(t), y(t), z(t)  (tres componentes)");
			return;
		}
		for (int k = 0; k < 3; k++) g3_strlcpy(o->e[k], p[k], OBJ3D_EXPR);
	}
	if (!o->enabled && (o->e[0][0])) o->enabled = true;
	g3_invalidate(a);
	app_mark_dirty(a);
}

// Evalúa una lista "v1, v2, ..." de expresiones reales. Devuelve cuántas leyó o -1.
static int eval_list(App *a, const char *text, double *v, int max)
{
	char buf[G3_EXPR_MAX + 1];
	g3_strlcpy(buf, text, sizeof buf);
	int n = 0;
	char *save = NULL;
	for (char *tok = strtok_r(buf, ",;", &save); tok; tok = strtok_r(NULL, ",;", &save)) {
		if (n >= max) return -1;
		CalcResult r;
		calc_execute(tok, &a->cfg.s, &a->st, app_scratch(), &r);
		if (r.err || r.v.kind != VAL_NUM || r.v.n.kind == NUM_COMPLEX) { app_toast(a, "Valor no v\xC3\xA1lido: %s", tok); return -1; }
		v[n++] = num_to_double(&r.v.n);
	}
	return n;
}

static void on_edit_domain(App *a, const char *text, int tag)
{
	(void)tag;
	// "xmin, xmax, ymin, ymax" (cada valor puede ser una expresión: -2pi)
	double v[4];
	int n = eval_list(a, text, v, 4);
	if (n < 0) return;
	if (n == 2) { v[2] = v[0]; v[3] = v[1]; n = 4; }
	if (n != 4 || !(v[1] > v[0]) || !(v[3] > v[2]) || v[1] - v[0] > 1e6 || v[3] - v[2] > 1e6) {
		app_toast(a, "Usa: xmin, xmax, ymin, ymax  (min < max)");
		return;
	}
	a->cfg.dom.xmin = v[0]; a->cfg.dom.xmax = v[1];
	a->cfg.dom.ymin = v[2]; a->cfg.dom.ymax = v[3];
	g3_invalidate(a);
	app_mark_dirty(a);
}

static void on_edit_trange(App *a, const char *text, int tag)
{
	double v[2];
	int n = eval_list(a, text, v, 2);
	if (n < 0) return;
	if (n != 2 || !(v[1] > v[0]) || v[1] - v[0] > 1e6) { app_toast(a, "Usa: tmin, tmax  (tmin < tmax)"); return; }
	a->cfg.obj[tag].t0 = v[0];
	a->cfg.obj[tag].t1 = v[1];
	g3_invalidate(a);
	app_mark_dirty(a);
}

static void edit_text(App *a, int i)
{
	Obj3D *o = &a->cfg.obj[i];
	char t[3 * OBJ3D_EXPR + 8], title[48];
	if (o->type == OBJ_SURFACE) {
		snprintf(title, sizeof title, "Objeto %d: superficie z = f(x,y)", i + 1);
		edit_begin(a, title, o->e[0], on_edit_expr, i);
		g3_strlcpy(a->edit.help, "Variables x e y. Ej.: x^2+y^2, sin(x)cos(y)", sizeof a->edit.help);
	} else {
		snprintf(t, sizeof t, "%s, %s, %s", o->e[0], o->e[1], o->e[2]);
		if (!o->e[0][0] && !o->e[1][0] && !o->e[2][0]) t[0] = 0;
		snprintf(title, sizeof title, "Objeto %d: curva x(t), y(t), z(t)", i + 1);
		edit_begin(a, title, t, on_edit_expr, i);
		g3_strlcpy(a->edit.help, "Tres componentes con t. Ej.: cos(t), sin(t), t/5", sizeof a->edit.help);
	}
	a->kb.page = 0;
}

static void reset_camera(Graph3DState *g)
{
	g->yaw = 0.6f;
	g->pitch = 0.45f;
	g->dist = 3.2f;
	g->panx = g->pany = 0;
}

static void set_mesh(App *a, int n)
{
	if (n < SURF_MIN_N) n = SURF_MIN_N;
	if (n > SURF_MAX_N) n = SURF_MAX_N;
	if (n != a->cfg.mesh_n) { a->cfg.mesh_n = n; g3_invalidate(a); app_mark_dirty(a); }
}

// distribución del panel inferior
#define ROW1 24      // objetos
#define ROW2 52      // expresión
#define ROW3 78      // dominio / intervalo, tipo, color
#define ROW4 104     // malla, altura
#define ROW5 132     // estéreo, profundidad, cámara, recalcular
#define PAD_Y 164
#define CHIP_W 79

void g3_update(App *a, const Input *in)
{
	Graph3DState *g = &a->g3;
	if (g->sel < 0 || g->sel >= OBJ3D_MAX) g->sel = 0;
	if (!g->compiled) start_compute(a);
	if (g->computing) {
		// cálculo incremental: ~10 ms por fotograma para no bloquear la interfaz
		u64 t0 = osGetTime();
		while (g->computing && osGetTime() - t0 < 10) {
			int i = g->comp_i;
			if (surf_step(&grid[i], &rt[i].p[0], &a->cfg.dom, 1)) {
				g->surf_done++;
				g->comp_i = next_surface(a, i + 1);
				if (g->comp_i < 0) finish_compute(a);
				else surf_begin(&grid[g->comp_i], rt[g->comp_i].n);
			}
		}
		if (g->computing && (in->down & KEY_B)) { g->computing = false; app_toast(a, "C\xC3\xA1lculo cancelado"); }
	}
	// cámara
	if (in->cx || in->cy) {
		g->yaw += in->cx * 0.00035f;
		g->pitch -= in->cy * 0.00030f;
	}
	if (in->held & KEY_DLEFT) g->panx -= 0.03f;
	if (in->held & KEY_DRIGHT) g->panx += 0.03f;
	if (in->held & KEY_DUP) g->pany += 0.03f;
	if (in->held & KEY_DDOWN) g->pany -= 0.03f;
	if (in->held & KEY_X) g->dist *= 0.97f;
	if (in->held & KEY_Y) g->dist *= 1.03f;
	if (g->dist < 1.3f) g->dist = 1.3f;
	if (g->dist > 12) g->dist = 12;
	if (g->pitch > 1.55f) g->pitch = 1.55f;
	if (g->pitch < -1.55f) g->pitch = -1.55f;
	if (g->panx > 2) g->panx = 2;
	if (g->panx < -2) g->panx = -2;
	if (g->pany > 2) g->pany = 2;
	if (g->pany < -2) g->pany = -2;
	if (in->down & KEY_SELECT) reset_camera(g);
	// cámara en movimiento: se usa la malla reducida unos fotogramas (modo auto)
	bool cam_input = in->cx || in->cy || (in->held & (KEY_DLEFT | KEY_DRIGHT | KEY_DUP | KEY_DDOWN | KEY_X | KEY_Y)) ||
	                 (in->t_held && in->ty0 >= PAD_Y && (in->tdx || in->tdy));
	if (cam_input) g->moving = MOVING_HOLD;
	else if (g->moving > 0) g->moving--;
	if (in->down & KEY_A) { edit_text(a, g->sel); return; }
	// arrastre en la zona táctil: girar
	if (in->t_held && in->ty0 >= PAD_Y && in->ty0 < 220 && !in->t_down) {
		g->yaw += in->tdx * 0.012f;
		g->pitch += in->tdy * 0.010f;
	}
	if (!in->t_down) return;
	Obj3D *o = &a->cfg.obj[g->sel];
	for (int i = 0; i < OBJ3D_MAX; i++) {
		float x = 2 + i * CHIP_W;
		if (touch_in(in, x, ROW1, 22, 26)) {
			// casilla: activar / desactivar
			a->cfg.obj[i].enabled = !a->cfg.obj[i].enabled;
			g->sel = i;
			g3_invalidate(a);
			app_mark_dirty(a);
			return;
		}
		if (touch_in(in, x + 22, ROW1, CHIP_W - 24, 26)) {
			if (g->sel == i) edit_text(a, i);
			g->sel = i;
			return;
		}
	}
	if (touch_in(in, 0, ROW2, BOT_W, 24)) edit_text(a, g->sel);
	else if (touch_in(in, 0, ROW3, 176, 24)) {
		char t[128], b1[24], b2[24], b3[24], b4[24];
		if (o->type == OBJ_SURFACE) {
			fmt_double(a->cfg.dom.xmin, 6, b1, sizeof b1); fmt_double(a->cfg.dom.xmax, 6, b2, sizeof b2);
			fmt_double(a->cfg.dom.ymin, 6, b3, sizeof b3); fmt_double(a->cfg.dom.ymax, 6, b4, sizeof b4);
			snprintf(t, sizeof t, "%s,%s,%s,%s", b1, b2, b3, b4);
			edit_begin(a, "Dominio: xmin,xmax,ymin,ymax", t, on_edit_domain, 0);
		} else {
			fmt_double(o->t0, 6, b1, sizeof b1); fmt_double(o->t1, 6, b2, sizeof b2);
			snprintf(t, sizeof t, "%s,%s", b1, b2);
			edit_begin(a, "Intervalo del par\xC3\xA1metro: tmin, tmax", t, on_edit_trange, g->sel);
			g3_strlcpy(a->edit.help, "Se admiten expresiones: 0, 4pi", sizeof a->edit.help);
		}
		a->kb.page = 0;
	} else if (touch_in(in, 178, ROW3, 70, 24)) {
		o->type = o->type == OBJ_SURFACE ? OBJ_CURVE : OBJ_SURFACE;
		if (o->type == OBJ_CURVE && !(o->t1 > o->t0)) { o->t0 = 0; o->t1 = 6.283185307179586; }
		app_toast(a, o->type == OBJ_CURVE ? "Objeto %d: curva param\xC3\xA9trica" : "Objeto %d: superficie", g->sel + 1);
		g3_invalidate(a);
		app_mark_dirty(a);
	} else if (touch_in(in, 250, ROW3, 68, 24)) {
		o->color = (uint8_t)((o->color + 1) % PAL_N);
		g3_invalidate(a);
		app_mark_dirty(a);
	}
	else if (touch_in(in, 52, ROW4, 32, 24)) set_mesh(a, a->cfg.mesh_n - 8);
	else if (touch_in(in, 116, ROW4, 32, 24)) set_mesh(a, a->cfg.mesh_n + 8);
	else if (touch_in(in, 222, ROW4, 32, 24)) { a->cfg.zscale = fmaxf(0.15f, a->cfg.zscale - 0.15f); g3_invalidate(a); app_mark_dirty(a); }
	else if (touch_in(in, 286, ROW4, 32, 24)) { a->cfg.zscale = fminf(1.5f, a->cfg.zscale + 0.15f); g3_invalidate(a); app_mark_dirty(a); }
	else if (touch_in(in, 2, ROW5, 74, 28)) {
		a->cfg.stereo = !a->cfg.stereo;
		app_toast(a, a->cfg.stereo ? "3D estereosc\xC3\xB3pico activado (usa el deslizador)" : "3D estereosc\xC3\xB3pico desactivado");
		app_mark_dirty(a);
	}
	else if (touch_in(in, 78, ROW5, 26, 28)) { a->cfg.stereo_depth = fmaxf(0.2f, a->cfg.stereo_depth - 0.1f); app_mark_dirty(a); }
	else if (touch_in(in, 144, ROW5, 26, 28)) { a->cfg.stereo_depth = fminf(1.0f, a->cfg.stereo_depth + 0.1f); app_mark_dirty(a); }
	else if (touch_in(in, 172, ROW5, 72, 28)) reset_camera(g);
	else if (touch_in(in, 246, ROW5, 72, 28)) g3_invalidate(a);
}

static void draw_colorbar(App *a)
{
	const Graph3DState *g3 = &a->g3;
	float x = TOP_W - 22, y0 = 40, h = 150;
	for (int i = 0; i < 30; i++) {
		float t0 = 1.0f - i / 30.0f;
		float z = g3->zlo + t0 * (g3->zhi - g3->zlo);
		float r, g, b;
		surf_color(z, g3->zlo, g3->zhi, &r, &g, &b);
		gfx_rect(x, y0 + i * h / 30, 10, h / 30 + 1, RGB((int)(r * 255), (int)(g * 255), (int)(b * 255)));
	}
	gfx_frame(x - 1, y0 - 1, 12, h + 2, 1, COL_LINE);
	char s[24];
	fmt_double(g3->zhi, 4, s, sizeof s);
	gfx_text(x + 11, y0 - 14, 0.34f, COL_DIM, AL_RIGHT, s);
	fmt_double(g3->zlo, 4, s, sizeof s);
	gfx_text(x + 11, y0 + h + 2, 0.34f, COL_DIM, AL_RIGHT, s);
	if (g3->zlo < 0 && g3->zhi > 0) {
		float yz = y0 + h * (g3->zhi / (g3->zhi - g3->zlo));
		gfx_rect(x - 4, yz, 16, 1, COL_TEXT);
		gfx_text(x - 6, yz - 6, 0.32f, COL_DIM, AL_RIGHT, "0");
	}
}

// Leyenda de objetos (varios objetos): color y expresión
static void draw_legend(App *a)
{
	float y = 22;
	for (int i = 0; i < OBJ3D_MAX; i++) {
		if (!rt[i].active) continue;
		const Obj3D *o = &a->cfg.obj[i];
		char s[3 * OBJ3D_EXPR + 16];
		if (o->type == OBJ_SURFACE) snprintf(s, sizeof s, "%d  z = %s", i + 1, o->e[0]);
		else snprintf(s, sizeof s, "%d  (%s, %s, %s)", i + 1, o->e[0], o->e[1], o->e[2]);
		gfx_rect(6, y + 3, 8, 8, pal_rgb(o->color, 1.0f));
		gfx_text_fit(18, y, 0.36f, COL_DIM, AL_LEFT, 200, s);
		y += 12;
	}
}

// Render alternativo por CPU: mallas de alambre y curvas proyectadas con citro2d.
static void draw_wire(App *a, const Camera3D *cam)
{
	Graph3DState *g = &a->g3;
	float zs = a->cfg.zscale;
	// caja de referencia: suelo y ejes
	static const float floor_pts[5][2] = {{-1, -1}, {1, -1}, {1, 1}, {-1, 1}, {-1, -1}};
	float x0, y0, x1, y1;
	for (int i = 0; i < 4; i++)
		if (r3d_project(cam, floor_pts[i][0], floor_pts[i][1], -zs, &x0, &y0) &&
		    r3d_project(cam, floor_pts[i + 1][0], floor_pts[i + 1][1], -zs, &x1, &y1))
			gfx_line(x0, y0, x1, y1, 1, RGB(0x38, 0x40, 0x55));
	if (r3d_project(cam, -1, -1, -zs, &x0, &y0)) {
		if (r3d_project(cam, 1.15f, -1, -zs, &x1, &y1)) gfx_line(x0, y0, x1, y1, 2, RGB(0xF2, 0x66, 0x59));
		if (r3d_project(cam, -1, 1.15f, -zs, &x1, &y1)) gfx_line(x0, y0, x1, y1, 2, RGB(0x73, 0xE6, 0x73));
		if (r3d_project(cam, -1, -1, zs * 1.15f, &x1, &y1)) gfx_line(x0, y0, x1, y1, 2, RGB(0x66, 0xA6, 0xFF));
	}
	if (!g->mesh_ready || g->preview) return;
	// presupuesto de líneas: citro2d admite un número fijo de objetos por fotograma
	// (C2D_Init) para las dos pantallas y los dos ojos; las mallas se submuestrean
	int budget = (gfx_stereo() ? WIRE_LINES / 2 : WIRE_LINES);
	for (int s = 0; s < OBJ3D_MAX; s++)
		if (rt[s].active && a->cfg.obj[s].type == OBJ_CURVE) budget -= cdata[s].n;
	int stride = 1;
	for (;; stride++) {
		int lines = 0;
		for (int s = 0; s < OBJ3D_MAX; s++)
			if (rt[s].active && a->cfg.obj[s].type == OBJ_SURFACE) {
				int m = (grid[s].n - 2) / stride + 2;
				lines += 2 * m * m;
			}
		if (lines <= budget || stride >= 8) break;
	}
	g->lod_step = stride;
	for (int s = 0; s < OBJ3D_MAX; s++) {
		if (!rt[s].active) continue;
		if (a->cfg.obj[s].type == OBJ_CURVE) {
			const CurveData *cd = &cdata[s];
			u32 c = pal_rgb(a->cfg.obj[s].color, 1.0f);
			bool have = false;
			float px = 0, py = 0, pp[3] = {0, 0, 0};
			for (int i = 0; i < cd->n; i++) {
				float p[3], sx, sy;
				if (!cd->ok[i]) { have = false; continue; }
				box_map(&box, zs, cd->x[i], cd->y[i], cd->z[i], p);
				bool in = fabsf(p[0]) <= 1.05f && fabsf(p[1]) <= 1.05f && fabsf(p[2]) <= zs * 1.05f;
				if (!in || !r3d_project(cam, p[0], p[1], p[2], &sx, &sy)) { have = false; continue; }
				float dx = p[0] - pp[0], dy = p[1] - pp[1], dz = p[2] - pp[2];
				if (have && dx * dx + dy * dy + dz * dz <= 0.25f) gfx_line(px, py, sx, sy, 2, c);
				px = sx; py = sy;
				memcpy(pp, p, sizeof pp);
				have = true;
			}
			continue;
		}
		SurfGrid *sg = &grid[s];
		SurfVertex *v = verts[s];
		int n = sg->n;
		r3d_project_many(cam, v, n * n, proj_x, proj_y, proj_vis);
		int st = stride;
		for (int j = 0; j < n; j = j + st < n - 1 || j == n - 1 ? j + st : n - 1)
			for (int i = 0; i < n; i = i + st < n - 1 || i == n - 1 ? i + st : n - 1) {
				int k = j * n + i;
				float z = sg->z[k];
				if (!proj_vis[k] || !isfinite(z) || z < sg->zlo || z > sg->zhi) continue;
				u32 c = RGB((int)(v[k].r * 255), (int)(v[k].g * 255), (int)(v[k].b * 255));
				int i1 = i + st < n ? i + st : n - 1, j1 = j + st < n ? j + st : n - 1;
				int nb[2] = {i < n - 1 ? j * n + i1 : -1, j < n - 1 ? j1 * n + i : -1};
				for (int t = 0; t < 2; t++) {
					int m = nb[t];
					if (m < 0 || !proj_vis[m] || !isfinite(sg->z[m]) || sg->z[m] < sg->zlo || sg->z[m] > sg->zhi) continue;
					if (fabsf(v[m].z - v[k].z) > 1.2f * zs * st) continue;   // salto brusco: hueco
					gfx_line(proj_x[k], proj_y[k], proj_x[m], proj_y[m], 1, c);
				}
			}
	}
}

void g3_draw_top(App *a, int eye, float iod)
{
	Graph3DState *g = &a->g3;
	bool lg = draw_count++ < 3;
	if (lg) dbg_log("g3_draw_top %d: inicio render_ok=%d cpu=%d mesh=%d", draw_count, render_ok, a->cfg.render_cpu, g->mesh_ready);
	Camera3D cam = {g->yaw, g->pitch, g->dist, g->panx, g->pany, a->cfg.zscale};
	gfx_rect_grad(0, 0, TOP_W, SCR_H, RGB(0x10, 0x13, 0x1B), RGB(0x1A, 0x1F, 0x2C));
	bool use_lod = false;
	if (a->cfg.render_cpu) draw_wire(a, &cam);
	else if (render_ok) {
		// elección del nivel de detalle (todas las superficies a la vez)
		use_lod = a->cfg.quality == 2 || g->scene_full ||
		          (a->cfg.quality == 0 && (g->moving > 0 || g->over_budget));
		int ranges[OBJ3D_MAX], nr = 0;
		bool any_lod = false;
		if (g->mesh_ready)
			for (int i = 0; i < OBJ3D_MAX; i++) {
				if (!rt[i].active) continue;
				int r = rt[i].range_full;
				if (use_lod && rt[i].range_lod >= 0) { r = rt[i].range_lod; any_lod = true; }
				if (r >= 0) ranges[nr++] = r;
			}
		r3d_draw(&cam, iod, ranges, nr);
		g->using_lod = use_lod && any_lod;
		// tiempo de GPU del fotograma anterior (citro3d), media móvil
		if (eye == 0) {
			float ms = r3d_gpu_ms();
			g->gpu_ms = g->gpu_ms * 0.9f + ms * 0.1f;
			if (!g->using_lod && g->mesh_ready && !g->preview) {
				g->gpu_full_ms = g->gpu_full_ms * 0.9f + ms * 0.1f;
				// histéresis: una vez superado el presupuesto se queda en la reducida
				// hasta que cambie la escena o la calidad
				if (g->gpu_full_ms > GPU_BUDGET_MS && a->cfg.quality == 0) g->over_budget = true;
			}
		}
	}
	if (lg) dbg_log("g3_draw_top: escena enviada");
	// etiquetas de los ejes (proyectadas)
	float sx, sy;
	char b1[24], b2[24], lab[160];
	float zs = a->cfg.zscale;
	if (r3d_project(&cam, 1.22f, -1, -zs, &sx, &sy)) gfx_text(sx, sy - 7, TS_SMALL, RGB(0xF2, 0x66, 0x59), AL_CENTER, "x");
	if (r3d_project(&cam, -1, 1.22f, -zs, &sx, &sy)) gfx_text(sx, sy - 7, TS_SMALL, RGB(0x73, 0xE6, 0x73), AL_CENTER, "y");
	if (r3d_project(&cam, -1, -1, zs * 1.22f, &sx, &sy)) gfx_text(sx, sy - 7, TS_SMALL, RGB(0x66, 0xA6, 0xFF), AL_CENTER, "z");
	if (g->mesh_ready) {
		fmt_double(box.x0, 3, b1, sizeof b1);
		fmt_double(box.x1, 3, b2, sizeof b2);
		if (r3d_project(&cam, -1, -1.12f, -zs, &sx, &sy)) gfx_text(sx, sy - 6, 0.32f, COL_DIM, AL_CENTER, b1);
		if (r3d_project(&cam, 1, -1.12f, -zs, &sx, &sy)) gfx_text(sx, sy - 6, 0.32f, COL_DIM, AL_CENTER, b2);
		fmt_double(box.y0, 3, b1, sizeof b1);
		fmt_double(box.y1, 3, b2, sizeof b2);
		if (r3d_project(&cam, -1.12f, -1, -zs, &sx, &sy)) gfx_text(sx, sy - 6, 0.32f, COL_DIM, AL_CENTER, b1);
		if (r3d_project(&cam, -1.12f, 1, -zs, &sx, &sy)) gfx_text(sx, sy - 6, 0.32f, COL_DIM, AL_CENTER, b2);
		if (g->nsurf + g->ncurve > 1) draw_legend(a);
		if (g->colormap) draw_colorbar(a);
		else {
			fmt_double(box.z0, 3, b1, sizeof b1);
			fmt_double(box.z1, 3, b2, sizeof b2);
			snprintf(lab, sizeof lab, "z: [%s, %s]", b1, b2);
			gfx_text(TOP_W - 6, 22, 0.34f, COL_DIM, AL_RIGHT, lab);
		}
	}
	// estado
	float y = SCR_H - 15;
	int nobj = g->nsurf + g->ncurve;
	if (g->err && nobj == 0) {
		snprintf(lab, sizeof lab, "Error: %s", g->msg);
		gfx_rect(0, y - 2, TOP_W, 17, RGBA(0x40, 0x10, 0x18, 0xE0));
		gfx_text_fit(6, y - 1, TS_SMALL, COL_ERROR, AL_LEFT, TOP_W - 12, lab);
	} else if (nobj == 0) {
		gfx_text(6, y, 0.36f, COL_DIM, AL_LEFT, "Ning\xC3\xBAn objeto activo: m\xC3\xA1rcalo en la pantalla inferior");
	} else if (g->mesh_ready && g->preview) {
		gfx_text(6, y, 0.36f, COL_DIM, AL_LEFT, "Vista previa 12x12 (calculando la malla completa)");
	} else if (g->mesh_ready) {
		char st[200];
		// métricas: nivel de detalle, triángulos, tiempo de cálculo y de GPU
		int drawn = 0;
		for (int i = 0; i < OBJ3D_MAX; i++) {
			if (!rt[i].active) continue;
			int r = g->using_lod && rt[i].range_lod >= 0 ? rt[i].range_lod : rt[i].range_full;
			if (r >= 0) drawn += r3d_range_verts(r) / 3;
		}
		const char *lvl = !g->using_lod ? "completa" : (g->moving > 0 ? "reducida (movimiento)" :
		                  g->over_budget ? "reducida (presupuesto GPU)" : "reducida");
		if (a->cfg.render_cpu)
			snprintf(st, sizeof st, "%d obj. (CPU, alambre)  malla %d%s  c\xC3\xA1lculo %.0f ms", nobj, g->built_n,
			         g->lod_step > 1 ? " (l\xC3\xADneas reducidas)" : "", g->compute_us / 1000.0);
		else
			snprintf(st, sizeof st, "%d obj.  malla %d %s  %d tri  c\xC3\xA1lculo %.0f ms  GPU %.1f ms", nobj, g->built_n,
			         lvl, drawn, g->compute_us / 1000.0, (double)g->gpu_ms);
		gfx_text(6, y, 0.34f, COL_DIM, AL_LEFT, st);
		st[0] = 0;
		if (g->err) snprintf(st + strlen(st), sizeof st - strlen(st), "%s  ", g->msg);
		if (g->undefined) snprintf(st + strlen(st), sizeof st - strlen(st), "%d pts no definidos  ", g->undefined);
		if (g->range_clipped || g->curve_clipped) snprintf(st + strlen(st), sizeof st - strlen(st), "valores extremos recortados  ");
		if (g->dropped) snprintf(st + strlen(st), sizeof st - strlen(st), "%d huecos/saltos  ", g->dropped);
		if (g->breaks) snprintf(st + strlen(st), sizeof st - strlen(st), "%d cortes en curvas", g->breaks);
		if (g->nsurf && g->dropped >= g->tris_total && g->ncurve == 0) snprintf(st, sizeof st, "La superficie no est\xC3\xA1 definida en el dominio");
		if (st[0]) gfx_text_fit(6, y - 13, 0.36f, g->err ? COL_ERROR : COL_WARN, AL_LEFT, TOP_W - 12, st);
	}
	if (g->computing) {
		// barra de progreso discreta: no tapa la vista previa
		const SurfGrid *sg = &grid[g->comp_i];
		float p = (g->surf_done + (float)sg->rows_done / sg->n) / (g->nsurf > 0 ? g->nsurf : 1);
		gfx_round_rect(8, 22, 250, 18, 4, RGBA(0x0B, 0x0E, 0x14, 0xE0));
		snprintf(lab, sizeof lab, "Calculando %d/%d (%dx%d)... %d%%  B: cancelar", g->surf_done + 1, g->nsurf, sg->n, sg->n, (int)(p * 100));
		gfx_text(14, 23, 0.36f, COL_TEXT, AL_LEFT, lab);
		gfx_rect(8, 38, 250 * p, 2, COL_ACCENT);
	}
	if (!render_ok) gfx_text(200, 120, TS_NORMAL, COL_ERROR, AL_CENTER, "No se pudo iniciar el render 3D");
	char title[320];
	const Obj3D *o0 = NULL;
	for (int i = 0; i < OBJ3D_MAX; i++) if (rt[i].active) { o0 = &a->cfg.obj[i]; break; }
	if (nobj == 1 && o0 && o0->type == OBJ_SURFACE)
		snprintf(title, sizeof title, "Gr\xC3\xA1" "fica 3D%s   z = %s", a->cfg.stereo ? " [est\xC3\xA9reo]" : "", o0->e[0]);
	else
		snprintf(title, sizeof title, "Gr\xC3\xA1" "fica 3D%s   %d superficie(s), %d curva(s)", a->cfg.stereo ? " [est\xC3\xA9reo]" : "", g->nsurf, g->ncurve);
	gfx_rect(0, 0, TOP_W, 18, COL_PANEL);
	draw_status_bar(a, title);
	if (lg) dbg_log("g3_draw_top: fin");
}

void g3_draw_bottom(App *a)
{
	Graph3DState *g = &a->g3;
	draw_tabs(a);
	// objetos
	for (int i = 0; i < OBJ3D_MAX; i++) {
		const Obj3D *o = &a->cfg.obj[i];
		float x = 2 + i * CHIP_W;
		bool sel = g->sel == i;
		gfx_round_rect(x, ROW1, CHIP_W - 2, 26, 4, sel ? KEY_OP_BG : COL_PANEL2);
		gfx_frame(x + 4, ROW1 + 6, 14, 14, 1, o->enabled ? pal_rgb(o->color, 1.0f) : COL_FAINT);
		if (o->enabled) gfx_rect(x + 7, ROW1 + 9, 8, 8, pal_rgb(o->color, 1.0f));
		char s[24];
		snprintf(s, sizeof s, "%d %s", i + 1, o->type == OBJ_SURFACE ? "Superf." : "Curva");
		u32 fg = rt[i].err && o->enabled ? COL_ERROR : (o->enabled ? COL_TEXT : COL_DIM);
		gfx_text(x + 22, ROW1 + 6, TS_SMALL, fg, AL_LEFT, s);
	}
	const Obj3D *o = &a->cfg.obj[g->sel];
	// expresión del objeto seleccionado
	char e[3 * OBJ3D_EXPR + 8];
	gfx_rect(0, ROW2, BOT_W, 24, COL_PANEL2);
	if (o->type == OBJ_SURFACE) {
		gfx_text(6, ROW2 + 4, TS_NORMAL, COL_ACCENT, AL_LEFT, "z =");
		g3_strlcpy(e, o->e[0], sizeof e);
	} else {
		gfx_text(6, ROW2 + 4, TS_NORMAL, COL_ACCENT, AL_LEFT, "r(t) =");
		snprintf(e, sizeof e, "(%s, %s, %s)", o->e[0], o->e[1], o->e[2]);
	}
	if (!o->e[0][0]) g3_strlcpy(e, "(vac\xC3\xADo: toca para escribir)", sizeof e);
	bool err = rt[g->sel].err && o->enabled;
	gfx_text_fit(o->type == OBJ_SURFACE ? 36 : 54, ROW2 + 4, TS_NORMAL, err ? COL_ERROR : (o->e[0][0] ? COL_TEXT : COL_FAINT),
	             AL_LEFT, BOT_W - 60, e);
	// dominio o intervalo; tipo; color
	char d[128], b1[20], b2[20], b3[20], b4[20];
	gfx_rect(0, ROW3, 176, 24, COL_PANEL);
	if (o->type == OBJ_SURFACE) {
		fmt_double(a->cfg.dom.xmin, 4, b1, sizeof b1); fmt_double(a->cfg.dom.xmax, 4, b2, sizeof b2);
		fmt_double(a->cfg.dom.ymin, 4, b3, sizeof b3); fmt_double(a->cfg.dom.ymax, 4, b4, sizeof b4);
		snprintf(d, sizeof d, "x:[%s,%s] y:[%s,%s]", b1, b2, b3, b4);
	} else {
		fmt_double(o->t0, 5, b1, sizeof b1); fmt_double(o->t1, 5, b2, sizeof b2);
		snprintf(d, sizeof d, "t: [%s, %s]", b1, b2);
	}
	gfx_text_fit(6, ROW3 + 5, TS_SMALL, COL_TEXT, AL_LEFT, 166, d);
	draw_button(178, ROW3, 70, 24, o->type == OBJ_SURFACE ? "Tipo: sup." : "Tipo: curva", KEY_CTL_BG, COL_TEXT, false);
	draw_button(250, ROW3, 68, 24, PAL_NAME[o->color & 7], KEY_CTL_BG, pal_rgb(o->color, 1.0f), false);
	// malla y altura
	char m[16];
	gfx_text(6, ROW4 + 5, TS_SMALL, COL_DIM, AL_LEFT, "Malla");
	draw_button(52, ROW4, 32, 24, "-", KEY_CTL_BG, COL_TEXT, false);
	snprintf(m, sizeof m, "%d", a->cfg.mesh_n);
	gfx_text(100, ROW4 + 4, TS_NORMAL, COL_TEXT, AL_CENTER, m);
	draw_button(116, ROW4, 32, 24, "+", KEY_CTL_BG, COL_TEXT, false);
	gfx_text(170, ROW4 + 5, TS_SMALL, COL_DIM, AL_LEFT, "Altura");
	draw_button(222, ROW4, 32, 24, "-", KEY_CTL_BG, COL_TEXT, false);
	snprintf(m, sizeof m, "%.2f", (double)a->cfg.zscale);
	gfx_text(270, ROW4 + 5, TS_SMALL, COL_TEXT, AL_CENTER, m);
	draw_button(286, ROW4, 32, 24, "+", KEY_CTL_BG, COL_TEXT, false);
	// estéreo y profundidad
	draw_button(2, ROW5, 74, 28, a->cfg.stereo ? "Est\xC3\xA9reo: s\xC3\xAD" : "Est\xC3\xA9reo: no", a->cfg.stereo ? KEY_OP_BG : KEY_CTL_BG, COL_TEXT, false);
	draw_button(78, ROW5, 26, 28, "-", KEY_CTL_BG, COL_TEXT, false);
	snprintf(m, sizeof m, "%d%%", (int)lroundf(a->cfg.stereo_depth * 100));
	gfx_text(124, ROW5 + 2, 0.32f, COL_DIM, AL_CENTER, "prof.");
	gfx_text(124, ROW5 + 13, TS_SMALL, COL_TEXT, AL_CENTER, m);
	draw_button(144, ROW5, 26, 28, "+", KEY_CTL_BG, COL_TEXT, false);
	draw_button(172, ROW5, 72, 28, "C\xC3\xA1mara inicial", KEY_CTL_BG, COL_TEXT, false);
	draw_button(246, ROW5, 72, 28, "Recalcular", KEY_CTL_BG, COL_TEXT, false);
	gfx_rect(4, PAD_Y, BOT_W - 8, 220 - PAD_Y - 2, COL_BG2);
	gfx_frame(4, PAD_Y, BOT_W - 8, 220 - PAD_Y - 2, 1, COL_LINE);
	gfx_text(BOT_W / 2, PAD_Y + 10, TS_SMALL, COL_FAINT, AL_CENTER, "Arrastra aqu\xC3\xAD para girar la escena");
	gfx_text(BOT_W / 2, PAD_Y + 28, 0.36f, COL_FAINT, AL_CENTER, "Casilla: mostrar/ocultar. Toca el objeto elegido para editarlo");
	draw_hints("Circle:girar  +:desplazar  X/Y:zoom  A:editar  B:cancelar  SEL:c\xC3\xA1mara");
}
