// Modo gráfica 3D: superficie z = f(x,y) con citro3d.
#include "ui/app.h"
#include "ui/theme.h"
#include "platform/gfx.h"
#include "graph3d/render3d.h"
#include "core/format.h"
#include "platform/dbglog.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

#define MAX_IDX ((SURF_MAX_N - 1) * (SURF_MAX_N - 1) * 6)
#define PREVIEW_N 12            // vista previa inmediata al cambiar la expresión
#define LOD_TARGET 16           // puntos por lado de la malla reducida
#define GPU_BUDGET_MS 22.0f     // presupuesto de GPU para la malla completa (~30 FPS con margen)
#define MOVING_HOLD 12          // fotogramas con malla reducida tras mover la cámara

static SurfGrid grid;
static SurfVertex verts[SURF_MAX_N * SURF_MAX_N];
static uint16_t idx[MAX_IDX];
static uint16_t lidx[MAX_IDX];
static SurfGrid pgrid;
static SurfVertex pverts[PREVIEW_N * PREVIEW_N];
static uint16_t pidx[(PREVIEW_N - 1) * (PREVIEW_N - 1) * 6];
static const char *const XY[] = {"x", "y"};
static const char *const EXAMPLES[] = {"x^2+y^2", "sin(sqrt(x^2+y^2))", "x*y", "sin(x)*cos(y)", "exp(-(x^2+y^2)/8)*cos(x)"};
static int example_i;
static bool render_ok;
static float proj_x[SURF_MAX_N * SURF_MAX_N], proj_y[SURF_MAX_N * SURF_MAX_N];
static uint8_t proj_vis[SURF_MAX_N * SURF_MAX_N];
static int draw_count;   // fotogramas 3D dibujados (para el registro de diagnóstico)

void g3_render_init(void) { render_ok = r3d_init(); }
void g3_render_exit(void) { r3d_exit(); }

void g3_invalidate(App *a)
{
	a->g3.compiled = false;
}

static void start_compute(App *a)
{
	Graph3DState *g = &a->g3;
	dbg_log("g3: compilar '%s' malla=%d render=%s", a->cfg.surf_expr, a->cfg.mesh_n, a->cfg.render_cpu ? "cpu" : "gpu");
	g->err = fx_compile(&g->prog, a->cfg.surf_expr, 2, XY, &a->cfg.s, &a->st, g->msg, sizeof g->msg);
	g->compiled = true;
	if (g->err) {
		if (!g->msg[0]) g3_strlcpy(g->msg, g3_err_name(g->err), sizeof g->msg);
		g->computing = false;
		return;
	}
	dbg_log("g3: compilado err=%d ops=%d", (int)g->err, g->prog.n);
	g->t_start = now_us();
	g->over_budget = false;
	g->scene_full = false;
	// vista previa inmediata de baja resolución (solo con la GPU): la interfaz
	// muestra algo en el mismo fotograma y la malla completa se calcula después
	if (!a->cfg.render_cpu && a->cfg.mesh_n > PREVIEW_N) {
		SurfMeshInfo pi;
		surf_begin(&pgrid, PREVIEW_N);
		while (!surf_step(&pgrid, &g->prog, &a->cfg.dom, PREVIEW_N)) {}
		surf_analyze(&pgrid);
		surf_build(&pgrid, a->cfg.zscale, pverts, pidx, (int)(sizeof pidx / sizeof pidx[0]), &pi);
		r3d_scene_clear();
		g->range_full = r3d_scene_add_indexed(pverts, pi.nverts, pidx, pi.nidx);
		g->range_lod = -1;
		r3d_scene_commit();
		g->zlo = pgrid.zlo;
		g->zhi = pgrid.zhi;
		g->mesh_ready = g->range_full >= 0;
		g->preview = true;
	} else g->mesh_ready = false;
	surf_begin(&grid, a->cfg.mesh_n);
	g->computing = true;
}

// Malla reducida: ~LOD_TARGET puntos por lado sobre los mismos vértices
static int lod_step_for(int n)
{
	int s = (n - 1) / (LOD_TARGET - 1);
	return s < 2 ? 1 : s;
}

static void upload_scene(App *a)
{
	Graph3DState *g = &a->g3;
	r3d_scene_clear();
	g->range_full = r3d_scene_add_indexed(verts, g->info.nverts, idx, g->info.nidx);
	g->range_lod = -1;
	g->lod_step = lod_step_for(grid.n);
	if (g->lod_step > 1) {
		int nl = surf_indices(&grid, verts, a->cfg.zscale, g->lod_step, lidx, MAX_IDX, NULL);
		g->range_lod = r3d_scene_add_indexed(verts, g->info.nverts, lidx, nl);
	}
	r3d_scene_commit();
	g->scene_full = g->range_full < 0;
	if (g->scene_full) app_toast(a, "Malla demasiado grande para la GPU: se muestra la reducida");
}

static void finish_compute(App *a)
{
	Graph3DState *g = &a->g3;
	dbg_log("g3: malla calculada, analizando");
	surf_analyze(&grid);
	dbg_log("g3: rango [%g, %g] indef=%d; construyendo", (double)grid.zlo, (double)grid.zhi, grid.undefined);
	surf_build(&grid, a->cfg.zscale, verts, idx, (int)(sizeof idx / sizeof idx[0]), &g->info);
	dbg_log("g3: construida nverts=%d nidx=%d", g->info.nverts, g->info.nidx);
	if (!a->cfg.render_cpu) upload_scene(a);
	g->zlo = grid.zlo;
	g->zhi = grid.zhi;
	g->undefined = grid.undefined;
	g->range_clipped = grid.range_clipped;
	g->preview = false;
	g->mesh_ready = true;
	g->computing = false;
	g->built_n = grid.n;
	g->compute_us = now_us() - g->t_start;
}

static void on_edit_expr(App *a, const char *text, int tag)
{
	(void)tag;
	const char *s = text;
	while (*s == ' ') s++;
	if ((s[0] == 'z' || s[0] == 'Z') && strchr(s, '=') && strchr(s, '=') < s + 3) s = strchr(s, '=') + 1;
	g3_strlcpy(a->cfg.surf_expr, s, sizeof a->cfg.surf_expr);
	g3_invalidate(a);
	app_mark_dirty(a);
}

static void on_edit_domain(App *a, const char *text, int tag)
{
	(void)tag;
	// "xmin, xmax, ymin, ymax" (cada valor puede ser una expresión: -2pi)
	char buf[G3_EXPR_MAX + 1];
	g3_strlcpy(buf, text, sizeof buf);
	double v[4];
	int n = 0;
	char *save = NULL;
	for (char *tok = strtok_r(buf, ",;", &save); tok && n < 4; tok = strtok_r(NULL, ",;", &save)) {
		CalcResult r;
		calc_execute(tok, &a->cfg.s, &a->st, app_scratch(), &r);
		if (r.err || r.v.kind != VAL_NUM || r.v.n.kind == NUM_COMPLEX) { app_toast(a, "Valor no v\xC3\xA1lido: %s", tok); return; }
		v[n++] = num_to_double(&r.v.n);
	}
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

#define ROW1 24
#define ROW2 52
#define ROW3 78
#define ROW4 108
#define PAD_Y 142

void g3_update(App *a, const Input *in)
{
	Graph3DState *g = &a->g3;
	if (!g->compiled) start_compute(a);
	if (g->computing) {
		// cálculo incremental: ~10 ms por fotograma para no bloquear la interfaz
		u64 t0 = osGetTime();
		bool done = false;
		while (!done && osGetTime() - t0 < 10) done = surf_step(&grid, &g->prog, &a->cfg.dom, 1);
		if (done) finish_compute(a);
		if (in->down & KEY_B) { g->computing = false; app_toast(a, "C\xC3\xA1lculo cancelado"); }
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
	if (in->down & KEY_A) {
		edit_begin(a, "Superficie z = f(x,y)", a->cfg.surf_expr, on_edit_expr, 0);
		g3_strlcpy(a->edit.help, "Variables x e y. Ej.: x^2+y^2, sin(x)cos(y)", sizeof a->edit.help);
		a->kb.page = 0;
		return;
	}
	// arrastre en la zona táctil: girar
	if (in->t_held && in->ty0 >= PAD_Y && in->ty0 < 220 && !in->t_down) {
		g->yaw += in->tdx * 0.012f;
		g->pitch += in->tdy * 0.010f;
	}
	if (!in->t_down) return;
	if (touch_in(in, 0, ROW1, BOT_W, 26)) {
		edit_begin(a, "Superficie z = f(x,y)", a->cfg.surf_expr, on_edit_expr, 0);
		g3_strlcpy(a->edit.help, "Variables x e y. Ej.: x^2+y^2, sin(x)cos(y)", sizeof a->edit.help);
		a->kb.page = 0;
	} else if (touch_in(in, 0, ROW2, BOT_W, 24)) {
		char t[128], b1[24], b2[24], b3[24], b4[24];
		fmt_double(a->cfg.dom.xmin, 6, b1, sizeof b1); fmt_double(a->cfg.dom.xmax, 6, b2, sizeof b2);
		fmt_double(a->cfg.dom.ymin, 6, b3, sizeof b3); fmt_double(a->cfg.dom.ymax, 6, b4, sizeof b4);
		snprintf(t, sizeof t, "%s,%s,%s,%s", b1, b2, b3, b4);
		edit_begin(a, "Dominio: xmin,xmax,ymin,ymax", t, on_edit_domain, 0);
		a->kb.page = 0;
	} else if (touch_in(in, 70, ROW3, 34, 26)) set_mesh(a, a->cfg.mesh_n - 8);
	else if (touch_in(in, 140, ROW3, 34, 26)) set_mesh(a, a->cfg.mesh_n + 8);
	else if (touch_in(in, 236, ROW3, 34, 26)) { a->cfg.zscale = fmaxf(0.15f, a->cfg.zscale - 0.15f); g3_invalidate(a); app_mark_dirty(a); }
	else if (touch_in(in, 282, ROW3, 34, 26)) { a->cfg.zscale = fminf(1.5f, a->cfg.zscale + 0.15f); g3_invalidate(a); app_mark_dirty(a); }
	else if (touch_in(in, 2, ROW4, 77, 30)) {
		a->cfg.stereo = !a->cfg.stereo;
		app_toast(a, a->cfg.stereo ? "3D estereosc\xC3\xB3pico activado (usa el deslizador)" : "3D estereosc\xC3\xB3pico desactivado");
		app_mark_dirty(a);
	}
	else if (touch_in(in, 81, ROW4, 77, 30)) reset_camera(g);
	else if (touch_in(in, 160, ROW4, 77, 30)) { g3_invalidate(a); }
	else if (touch_in(in, 239, ROW4, 79, 30)) {
		example_i = (example_i + 1) % (int)(sizeof EXAMPLES / sizeof EXAMPLES[0]);
		g3_strlcpy(a->cfg.surf_expr, EXAMPLES[example_i], sizeof a->cfg.surf_expr);
		g3_invalidate(a);
		app_mark_dirty(a);
	}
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

// Render alternativo por CPU: malla de alambre proyectada y dibujada con citro2d.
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
	if (!g->mesh_ready || g->err) return;
	int n = g->built_n;
	r3d_project_many(cam, verts, n * n, proj_x, proj_y, proj_vis);
	for (int j = 0; j < n; j++)
		for (int i = 0; i < n; i++) {
			int k = j * n + i;
			float z = grid.z[k];
			if (!proj_vis[k] || !isfinite(z) || z < grid.zlo || z > grid.zhi) continue;
			u32 c = RGB((int)(verts[k].r * 255), (int)(verts[k].g * 255), (int)(verts[k].b * 255));
			int nb[2] = {i + 1 < n ? k + 1 : -1, j + 1 < n ? k + n : -1};
			for (int t = 0; t < 2; t++) {
				int m = nb[t];
				if (m < 0 || !proj_vis[m] || !isfinite(grid.z[m]) || grid.z[m] < grid.zlo || grid.z[m] > grid.zhi) continue;
				if (fabsf(verts[m].z - verts[k].z) > 1.2f * zs) continue;   // salto brusco: hueco
				gfx_line(proj_x[k], proj_y[k], proj_x[m], proj_y[m], 1, c);
			}
		}
}

void g3_draw_top(App *a, int eye, float iod)
{
	Graph3DState *g = &a->g3;
	(void)eye;
	bool lg = draw_count++ < 3;
	if (lg) dbg_log("g3_draw_top %d: inicio render_ok=%d cpu=%d mesh=%d", draw_count, render_ok, a->cfg.render_cpu, g->mesh_ready);
	Camera3D cam = {g->yaw, g->pitch, g->dist, g->panx, g->pany, a->cfg.zscale};
	gfx_rect_grad(0, 0, TOP_W, SCR_H, RGB(0x10, 0x13, 0x1B), RGB(0x1A, 0x1F, 0x2C));
	if (a->cfg.render_cpu) draw_wire(a, &cam);
	else if (render_ok) {
		// elección del nivel de detalle
		bool lod_ok = g->range_lod >= 0;
		bool use_lod = lod_ok && (a->cfg.quality == 2 || g->scene_full ||
		                          (a->cfg.quality == 0 && (g->moving > 0 || g->over_budget)));
		int r = use_lod ? g->range_lod : g->range_full;
		r3d_draw(&cam, iod, &r, (g->mesh_ready && !g->err && r >= 0) ? 1 : 0);
		g->using_lod = use_lod;
		// tiempo de GPU del fotograma anterior (citro3d), media móvil
		if (eye == 0) {
			float ms = r3d_gpu_ms();
			g->gpu_ms = g->gpu_ms * 0.9f + ms * 0.1f;
			if (!use_lod && g->mesh_ready && !g->preview) {
				g->gpu_full_ms = g->gpu_full_ms * 0.9f + ms * 0.1f;
				// histéresis: una vez superado el presupuesto se queda en la reducida
				// hasta que cambie la malla o la calidad
				if (g->gpu_full_ms > GPU_BUDGET_MS && a->cfg.quality == 0) g->over_budget = true;
			}
		}
	}
	if (lg) dbg_log("g3_draw_top: superficie enviada");
	// etiquetas de los ejes (proyectadas)
	float sx, sy;
	char b1[24], b2[24], lab[160];
	float zs = a->cfg.zscale;
	if (r3d_project(&cam, 1.22f, -1, -zs, &sx, &sy)) gfx_text(sx, sy - 7, TS_SMALL, RGB(0xF2, 0x66, 0x59), AL_CENTER, "x");
	if (r3d_project(&cam, -1, 1.22f, -zs, &sx, &sy)) gfx_text(sx, sy - 7, TS_SMALL, RGB(0x73, 0xE6, 0x73), AL_CENTER, "y");
	if (r3d_project(&cam, -1, -1, zs * 1.22f, &sx, &sy)) gfx_text(sx, sy - 7, TS_SMALL, RGB(0x66, 0xA6, 0xFF), AL_CENTER, "z");
	fmt_double(a->cfg.dom.xmin, 3, b1, sizeof b1);
	fmt_double(a->cfg.dom.xmax, 3, b2, sizeof b2);
	if (r3d_project(&cam, -1, -1.12f, -zs, &sx, &sy)) gfx_text(sx, sy - 6, 0.32f, COL_DIM, AL_CENTER, b1);
	if (r3d_project(&cam, 1, -1.12f, -zs, &sx, &sy)) gfx_text(sx, sy - 6, 0.32f, COL_DIM, AL_CENTER, b2);
	fmt_double(a->cfg.dom.ymin, 3, b1, sizeof b1);
	fmt_double(a->cfg.dom.ymax, 3, b2, sizeof b2);
	if (r3d_project(&cam, -1.12f, -1, -zs, &sx, &sy)) gfx_text(sx, sy - 6, 0.32f, COL_DIM, AL_CENTER, b1);
	if (r3d_project(&cam, -1.12f, 1, -zs, &sx, &sy)) gfx_text(sx, sy - 6, 0.32f, COL_DIM, AL_CENTER, b2);
	if (g->mesh_ready && !g->err) draw_colorbar(a);
	// estado
	float y = SCR_H - 15;
	if (g->err) {
		snprintf(lab, sizeof lab, "Error: %s", g->msg);
		gfx_rect(0, y - 2, TOP_W, 17, RGBA(0x40, 0x10, 0x18, 0xE0));
		gfx_text_fit(6, y - 1, TS_SMALL, COL_ERROR, AL_LEFT, TOP_W - 12, lab);
	} else if (g->mesh_ready && g->preview) {
		gfx_text(6, y, 0.36f, COL_DIM, AL_LEFT, "Vista previa 12x12 (calculando la malla completa)");
	} else if (g->mesh_ready) {
		char st[160];
		int tot = (g->built_n - 1) * (g->built_n - 1) * 2;
		// métricas: malla dibujada, nivel de detalle, tiempo de cálculo y de GPU
		int drawn = r3d_range_verts(g->using_lod ? g->range_lod : g->range_full) / 3;
		const char *lvl = !g->using_lod ? "completa" : (g->moving > 0 ? "reducida (movimiento)" :
		                  g->over_budget ? "reducida (presupuesto GPU)" : "reducida");
		if (a->cfg.render_cpu) {
			snprintf(st, sizeof st, "Malla %dx%d (CPU, alambre)  c\xC3\xA1lculo %.0f ms", g->built_n, g->built_n,
			         g->compute_us / 1000.0);
		} else {
			snprintf(st, sizeof st, "Malla %dx%d %s  %d tri  c\xC3\xA1lculo %.0f ms  GPU %.1f ms", g->built_n, g->built_n,
			         lvl, drawn, g->compute_us / 1000.0, (double)g->gpu_ms);
		}
		gfx_text(6, y, 0.34f, COL_DIM, AL_LEFT, st);
		st[0] = 0;
		if (g->undefined) snprintf(st + strlen(st), sizeof st - strlen(st), "%d pts no definidos  ", g->undefined);
		if (g->range_clipped) snprintf(st + strlen(st), sizeof st - strlen(st), "valores extremos recortados  ");
		if (g->info.dropped_tris && g->info.dropped_tris < tot) snprintf(st + strlen(st), sizeof st - strlen(st), "%d huecos/saltos", g->info.dropped_tris);
		if (g->info.dropped_tris >= tot) snprintf(st, sizeof st, "La superficie no est\xC3\xA1 definida en el dominio");
		if (st[0]) gfx_text(6, y - 13, 0.36f, COL_WARN, AL_LEFT, st);
	}
	if (g->computing) {
		// barra de progreso discreta: no tapa la vista previa
		float p = (float)grid.rows_done / grid.n;
		gfx_round_rect(8, 22, 230, 18, 4, RGBA(0x0B, 0x0E, 0x14, 0xE0));
		snprintf(lab, sizeof lab, "Calculando %dx%d... %d%%  (B: cancelar)", grid.n, grid.n, (int)(p * 100));
		gfx_text(14, 23, 0.36f, COL_TEXT, AL_LEFT, lab);
		gfx_rect(8, 38, 230 * p, 2, COL_ACCENT);
	}
	if (!render_ok) gfx_text(200, 120, TS_NORMAL, COL_ERROR, AL_CENTER, "No se pudo iniciar el render 3D");
	char title[320];
	snprintf(title, sizeof title, "Gr\xC3\xA1" "fica 3D%s   z = %s", a->cfg.stereo ? " [est\xC3\xA9reo]" : "", a->cfg.surf_expr);
	gfx_rect(0, 0, TOP_W, 18, COL_PANEL);
	draw_status_bar(a, title);
	if (lg) dbg_log("g3_draw_top: fin");
}

void g3_draw_bottom(App *a)
{
	Graph3DState *g = &a->g3;
	draw_tabs(a);
	gfx_rect(0, ROW1, BOT_W, 26, COL_PANEL2);
	gfx_text(6, ROW1 + 5, TS_NORMAL, COL_ACCENT, AL_LEFT, "z =");
	gfx_text_fit(36, ROW1 + 5, TS_NORMAL, g->err ? COL_ERROR : COL_TEXT, AL_LEFT, BOT_W - 42, a->cfg.surf_expr);
	char d[128], b1[20], b2[20], b3[20], b4[20];
	fmt_double(a->cfg.dom.xmin, 4, b1, sizeof b1); fmt_double(a->cfg.dom.xmax, 4, b2, sizeof b2);
	fmt_double(a->cfg.dom.ymin, 4, b3, sizeof b3); fmt_double(a->cfg.dom.ymax, 4, b4, sizeof b4);
	snprintf(d, sizeof d, "x: [%s, %s]   y: [%s, %s]", b1, b2, b3, b4);
	gfx_rect(0, ROW2, BOT_W, 24, COL_PANEL);
	gfx_text(6, ROW2 + 5, TS_SMALL, COL_DIM, AL_LEFT, "Dominio");
	gfx_text_fit(64, ROW2 + 5, TS_SMALL, COL_TEXT, AL_LEFT, BOT_W - 70, d);
	char m[16];
	gfx_text(6, ROW3 + 6, TS_SMALL, COL_DIM, AL_LEFT, "Malla");
	draw_button(70, ROW3, 34, 26, "-", KEY_CTL_BG, COL_TEXT, false);
	snprintf(m, sizeof m, "%d", a->cfg.mesh_n);
	gfx_text(122, ROW3 + 5, TS_NORMAL, COL_TEXT, AL_CENTER, m);
	draw_button(140, ROW3, 34, 26, "+", KEY_CTL_BG, COL_TEXT, false);
	gfx_text(186, ROW3 + 6, TS_SMALL, COL_DIM, AL_LEFT, "Altura");
	draw_button(236, ROW3, 34, 26, "-", KEY_CTL_BG, COL_TEXT, false);
	draw_button(282, ROW3, 34, 26, "+", KEY_CTL_BG, COL_TEXT, false);
	draw_button(2, ROW4, 77, 30, a->cfg.stereo ? "Est\xC3\xA9reo: s\xC3\xAD" : "Est\xC3\xA9reo: no", a->cfg.stereo ? KEY_OP_BG : KEY_CTL_BG, COL_TEXT, false);
	draw_button(81, ROW4, 77, 30, "C\xC3\xA1mara inicial", KEY_CTL_BG, COL_TEXT, false);
	draw_button(160, ROW4, 77, 30, "Recalcular", KEY_CTL_BG, COL_TEXT, false);
	draw_button(239, ROW4, 79, 30, "Ejemplo", KEY_FN_BG, COL_TEXT, false);
	gfx_rect(4, PAD_Y, BOT_W - 8, 220 - PAD_Y - 2, COL_BG2);
	gfx_frame(4, PAD_Y, BOT_W - 8, 220 - PAD_Y - 2, 1, COL_LINE);
	gfx_text(BOT_W / 2, PAD_Y + 26, TS_SMALL, COL_FAINT, AL_CENTER, "Arrastra aqu\xC3\xAD para girar la superficie");
	gfx_text(BOT_W / 2, PAD_Y + 42, 0.36f, COL_FAINT, AL_CENTER, "Si el rango cruza z = 0: azul < 0, blanco = 0, rojo > 0");
	gfx_text(BOT_W / 2, PAD_Y + 56, 0.36f, COL_FAINT, AL_CENTER, "Huecos: puntos no definidos o saltos bruscos");
	draw_hints("Circle:girar  +:desplazar  X/Y:zoom  A:editar  B:cancelar  SEL:c\xC3\xA1mara");
}
