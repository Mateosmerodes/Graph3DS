#include "graph3d/render3d.h"
#include <3ds.h>
#include <citro3d.h>
#include <citro2d.h>
#include <string.h>
#include "surface_shbin.h"
#include "platform/dbglog.h"

#define MAX_AXIS_VERTS 600

static DVLB_s *dvlb;
static shaderProgram_s prog;
static int u_proj, u_mv;
static C3D_AttrInfo attr;
static SurfVertex *vbuf;     // [ejes (MAX_AXIS_VERTS) | escena (R3D_SCENE_VERTS)]
static SurfVertex *axes;     // = vbuf
static SurfVertex *scene;    // = vbuf + MAX_AXIS_VERTS
static int naxes, scene_used, nranges;
static struct { int first, count; } ranges[R3D_MAX_RANGES];
static bool ready;
static float axes_zscale = -1;

#define FOVY 45.0f
#define ZNEAR 0.1f
#define ZFAR 50.0f

static void quad(SurfVertex *v, int *n, const float a[3], const float b[3], const float c[3], const float d[3], float r, float g, float bl)
{
	const float *p[6] = {a, b, c, a, c, d};
	for (int i = 0; i < 6 && *n < MAX_AXIS_VERTS; i++) {
		SurfVertex *o = &v[(*n)++];
		o->x = p[i][0]; o->y = p[i][1]; o->z = p[i][2];
		o->r = r; o->g = g; o->b = bl;
	}
}

// segmento visible desde cualquier ángulo: dos cintas cruzadas
static void seg(SurfVertex *v, int *n, float x0, float y0, float z0, float x1, float y1, float z1, float w, float r, float g, float b)
{
	float dx = x1 - x0, dy = y1 - y0, dz = z1 - z0;
	// dos direcciones perpendiculares aproximadas
	float u[3], t[3];
	if (dx * dx > dy * dy && dx * dx > dz * dz) { u[0] = 0; u[1] = w; u[2] = 0; t[0] = 0; t[1] = 0; t[2] = w; }
	else if (dy * dy > dz * dz) { u[0] = w; u[1] = 0; u[2] = 0; t[0] = 0; t[1] = 0; t[2] = w; }
	else { u[0] = w; u[1] = 0; u[2] = 0; t[0] = 0; t[1] = w; t[2] = 0; }
	float a[3] = {x0 - u[0], y0 - u[1], z0 - u[2]}, b2[3] = {x1 - u[0], y1 - u[1], z1 - u[2]};
	float c[3] = {x1 + u[0], y1 + u[1], z1 + u[2]}, d[3] = {x0 + u[0], y0 + u[1], z0 + u[2]};
	quad(v, n, a, b2, c, d, r, g, b);
	float e[3] = {x0 - t[0], y0 - t[1], z0 - t[2]}, f[3] = {x1 - t[0], y1 - t[1], z1 - t[2]};
	float gg[3] = {x1 + t[0], y1 + t[1], z1 + t[2]}, h[3] = {x0 + t[0], y0 + t[1], z0 + t[2]};
	quad(v, n, e, f, gg, h, r, g, b);
}

static void build_axes(float zs)
{
	int n = 0;
	float fz = -zs;   // suelo de la caja
	const float W = 0.006f;
	// rejilla del suelo
	for (int i = 0; i <= 4; i++) {
		float c = -1.0f + 0.5f * i;
		seg(axes, &n, c, -1, fz, c, 1, fz, W * 0.6f, 0.22f, 0.26f, 0.34f);
		seg(axes, &n, -1, c, fz, 1, c, fz, W * 0.6f, 0.22f, 0.26f, 0.34f);
	}
	// ejes de referencia de la caja (x rojo, y verde, z azul)
	seg(axes, &n, -1, -1, fz, 1.15f, -1, fz, W * 1.6f, 0.95f, 0.40f, 0.35f);
	seg(axes, &n, -1, -1, fz, -1, 1.15f, fz, W * 1.6f, 0.45f, 0.90f, 0.45f);
	seg(axes, &n, -1, -1, fz, -1, -1, zs * 1.15f, W * 1.6f, 0.40f, 0.65f, 1.00f);
	// aristas verticales tenues
	seg(axes, &n, 1, 1, fz, 1, 1, zs, W * 0.5f, 0.25f, 0.29f, 0.38f);
	seg(axes, &n, 1, -1, fz, 1, -1, zs, W * 0.5f, 0.25f, 0.29f, 0.38f);
	seg(axes, &n, -1, 1, fz, -1, 1, zs, W * 0.5f, 0.25f, 0.29f, 0.38f);
	naxes = n;
	GSPGPU_FlushDataCache(axes, sizeof(SurfVertex) * MAX_AXIS_VERTS);
	axes_zscale = zs;
}


bool r3d_init(void)
{
	dvlb = DVLB_ParseFile((u32 *)surface_shbin, surface_shbin_size);
	if (!dvlb) return false;
	shaderProgramInit(&prog);
	shaderProgramSetVsh(&prog, &dvlb->DVLE[0]);
	u_proj = shaderInstanceGetUniformLocation(prog.vertexShader, "projection");
	u_mv = shaderInstanceGetUniformLocation(prog.vertexShader, "modelView");
	AttrInfo_Init(&attr);
	AttrInfo_AddLoader(&attr, 0, GPU_FLOAT, 3);
	AttrInfo_AddLoader(&attr, 1, GPU_FLOAT, 3);
	size_t bytes = sizeof(SurfVertex) * (MAX_AXIS_VERTS + R3D_SCENE_VERTS);
	vbuf = (SurfVertex *)linearAlloc(bytes);
	axes = vbuf;
	scene = vbuf ? vbuf + MAX_AXIS_VERTS : NULL;
	ready = vbuf != NULL;
	dbg_log("r3d_init: dvlb=%p uproj=%d umv=%d vbuf=%p(pa %08lx) %u bytes ready=%d",
	        (void *)dvlb, u_proj, u_mv, (void *)vbuf, (unsigned long)(vbuf ? osConvertVirtToPhys(vbuf) : 0),
	        (unsigned)bytes, ready);
	return ready;
}

void r3d_exit(void)
{
	if (vbuf) linearFree(vbuf);
	vbuf = axes = scene = NULL;
	if (dvlb) {
		shaderProgramFree(&prog);
		DVLB_Free(dvlb);
		dvlb = NULL;
	}
	ready = false;
}

void r3d_scene_clear(void)
{
	scene_used = 0;
	nranges = 0;
}

static int new_range(int count)
{
	if (!ready || nranges >= R3D_MAX_RANGES || count < 0 || scene_used + count > R3D_SCENE_VERTS) return -1;
	ranges[nranges].first = MAX_AXIS_VERTS + scene_used;
	ranges[nranges].count = count;
	scene_used += count;
	return nranges++;
}

int r3d_scene_add_indexed(const SurfVertex *v, int nverts, const uint16_t *idx, int nidx)
{
	nidx -= nidx % 3;
	int id = new_range(nidx);
	if (id < 0) return -1;
	SurfVertex *dst = vbuf + ranges[id].first;
	for (int i = 0; i < nidx; i++) dst[i] = v[idx[i] < nverts ? idx[i] : 0];
	return id;
}

int r3d_scene_add_tris(const SurfVertex *tris, int n)
{
	n -= n % 3;
	int id = new_range(n);
	if (id < 0) return -1;
	memcpy(vbuf + ranges[id].first, tris, sizeof(SurfVertex) * n);
	return id;
}

void r3d_scene_commit(void)
{
	if (ready && scene_used > 0) GSPGPU_FlushDataCache(scene, sizeof(SurfVertex) * scene_used);
	dbg_log("r3d_scene_commit: %d rangos, %d vertices", nranges, scene_used);
}

int r3d_range_verts(int id) { return (id >= 0 && id < nranges) ? ranges[id].count : 0; }
int r3d_scene_used(void) { return scene_used; }
float r3d_gpu_ms(void) { return C3D_GetDrawingTime(); }

static void model_view(const Camera3D *c, C3D_Mtx *mv)
{
	Mtx_Identity(mv);
	Mtx_Translate(mv, c->panx, c->pany, -c->dist, true);
	Mtx_RotateX(mv, c->pitch, true);
	Mtx_RotateY(mv, c->yaw, true);
	// caja de la superficie (x, y, z arriba) -> GPU (X, Y arriba, Z hacia el observador)
	C3D_Mtx m;
	Mtx_Zeros(&m);
	m.r[0].x = 1.0f;
	m.r[1].z = 1.0f;
	m.r[2].y = -1.0f;
	m.r[3].w = 1.0f;
	Mtx_Multiply(mv, mv, &m);
}

void r3d_draw(const Camera3D *cam, float iod, const int *sel, int nsel)
{
	if (!ready) return;
	static int ncalls;
	bool lg = ncalls++ < 3;   // solo las primeras llamadas
#define DL(...) do { if (lg) dbg_log(__VA_ARGS__); } while (0)
	DL("r3d_draw %d: inicio rangos=%d iod=%.3f", ncalls, nsel, (double)iod);
	if (axes_zscale != cam->zscale) build_axes(cam->zscale);
	C2D_Flush();
	C3D_BindProgram(&prog);
	C3D_SetAttrInfo(&attr);
	C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
	C3D_CullFace(GPU_CULL_NONE);
	// la mezcla alfa se deja como la configura citro2d (la malla es opaca, alfa = 1):
	// si se cambia, citro2d no la restaura y el texto se dibuja como bloques
	C3D_TexEnv *env = C3D_GetTexEnv(0);
	C3D_TexEnvInit(env);
	C3D_TexEnvSrc(env, C3D_Both, GPU_PRIMARY_COLOR, 0, 0);
	C3D_TexEnvFunc(env, C3D_Both, GPU_REPLACE);
	for (int i = 1; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));
	C3D_Mtx proj, mv;
	Mtx_PerspStereoTilt(&proj, C3D_AngleFromDegrees(FOVY), C3D_AspectRatioTop, ZNEAR, ZFAR, iod, 2.0f, false);
	model_view(cam, &mv);
	C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, u_proj, &proj);
	C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, u_mv, &mv);
	// un solo búfer para todo el fotograma
	C3D_BufInfo *bi = C3D_GetBufInfo();
	BufInfo_Init(bi);
	BufInfo_Add(bi, vbuf, sizeof(SurfVertex), 2, 0x10);
	if (naxes) C3D_DrawArrays(GPU_TRIANGLES, 0, naxes);
	for (int i = 0; i < nsel; i++) {
		int id = sel[i];
		if (id < 0 || id >= nranges || ranges[id].count <= 0) continue;
		C3D_DrawArrays(GPU_TRIANGLES, ranges[id].first, ranges[id].count);
	}
	DL("r3d_draw: enviado");
	// devolver el estado a citro2d; la superposición 2D se pinta encima sin
	// prueba de profundidad (orden de pintor)
	C2D_Prepare();
	C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
#undef DL
}

int r3d_project_many(const Camera3D *cam, const SurfVertex *v, int n, float *sx, float *sy, uint8_t *vis)
{
	C3D_Mtx proj, mv, pm;
	Mtx_Persp(&proj, C3D_AngleFromDegrees(FOVY), C3D_AspectRatioTop, ZNEAR, ZFAR, false);
	model_view(cam, &mv);
	Mtx_Multiply(&pm, &proj, &mv);
	int nvis = 0;
	for (int i = 0; i < n; i++) {
		C3D_FVec c = Mtx_MultiplyFVec4(&pm, FVec4_New(v[i].x, v[i].y, v[i].z, 1.0f));
		vis[i] = c.w > 0.01f;
		if (!vis[i]) continue;
		sx[i] = (c.x / c.w + 1.0f) * 200.0f;
		sy[i] = (1.0f - c.y / c.w) * 120.0f;
		nvis++;
	}
	return nvis;
}

bool r3d_project(const Camera3D *cam, float x, float y, float z, float *sx, float *sy)
{
	C3D_Mtx proj, mv, pm;
	Mtx_Persp(&proj, C3D_AngleFromDegrees(FOVY), C3D_AspectRatioTop, ZNEAR, ZFAR, false);
	model_view(cam, &mv);
	Mtx_Multiply(&pm, &proj, &mv);
	C3D_FVec p = FVec4_New(x, y, z, 1.0f);
	C3D_FVec c = Mtx_MultiplyFVec4(&pm, p);
	if (c.w <= 0.01f) return false;
	*sx = (c.x / c.w + 1.0f) * 200.0f;
	*sy = (1.0f - c.y / c.w) * 120.0f;
	return true;
}
