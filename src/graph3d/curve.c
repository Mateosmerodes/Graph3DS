#include "graph3d/curve.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

int curve_sample(FxProg *px, FxProg *py, FxProg *pz, double t0, double t1, int n, CurveData *cd)
{
	if (n < 2) n = 2;
	if (n > CURVE_MAX_PTS) n = CURVE_MAX_PTS;
	cd->n = n;
	cd->undefined = 0;
	int good = 0;
	for (int i = 0; i < n; i++) {
		double t = t0 + (t1 - t0) * i / (n - 1);
		double x = fx_eval(px, t, 0), y = fx_eval(py, t, 0), z = fx_eval(pz, t, 0);
		bool ok = isfinite(x) && isfinite(y) && isfinite(z) && fabs(x) < 1e30 && fabs(y) < 1e30 && fabs(z) < 1e30;
		cd->ok[i] = ok;
		cd->x[i] = ok ? (float)x : 0;
		cd->y[i] = ok ? (float)y : 0;
		cd->z[i] = ok ? (float)z : 0;
		if (ok) good++; else cd->undefined++;
	}
	return good;
}

static int cmpf(const void *a, const void *b)
{
	float x = *(const float *)a, y = *(const float *)b;
	return x < y ? -1 : x > y;
}

// Rango robusto de un eje: si hay valores aislados muy alejados (asíntotas) se
// recorta al 5-95 % ampliado, como en las superficies.
static bool robust_range(const CurveData *cd, const float *v, float *lo, float *hi)
{
	static float tmp[CURVE_MAX_PTS];
	int cnt = 0;
	for (int i = 0; i < cd->n; i++) if (cd->ok[i]) tmp[cnt++] = v[i];
	if (!cnt) return false;
	qsort(tmp, cnt, sizeof(float), cmpf);
	float mn = tmp[0], mx = tmp[cnt - 1];
	float p05 = tmp[(int)(0.05 * (cnt - 1))], p95 = tmp[(int)(0.95 * (cnt - 1))];
	*lo = mn; *hi = mx;
	if (p95 - p05 > 0 && mx - mn > 20.0f * (p95 - p05)) {
		float span = p95 - p05;
		*lo = fmaxf(mn, p05 - 0.5f * span);
		*hi = fminf(mx, p95 + 0.5f * span);
		return true;
	}
	return false;
}

bool curve_extend_box(const CurveData *cd, Box3 *b, bool xy, bool z)
{
	float lo, hi;
	bool clip = false;
	if (xy) {
		if (robust_range(cd, cd->x, &lo, &hi)) clip = true;
		if (cd->n - cd->undefined > 0) { b->x0 = fmin(b->x0, lo); b->x1 = fmax(b->x1, hi); }
		if (robust_range(cd, cd->y, &lo, &hi)) clip = true;
		if (cd->n - cd->undefined > 0) { b->y0 = fmin(b->y0, lo); b->y1 = fmax(b->y1, hi); }
	}
	if (z) {
		if (robust_range(cd, cd->z, &lo, &hi)) clip = true;
		if (cd->n - cd->undefined > 0) { b->z0 = fmin(b->z0, lo); b->z1 = fmax(b->z1, hi); }
	}
	return clip;
}

static void fix_range(double *a, double *b)
{
	if (!(*a <= *b) || !isfinite(*a) || !isfinite(*b)) { *a = -1; *b = 1; return; }
	double span = *b - *a;
	if (span < 1e-9 * fmax(1.0, fabs(*a))) { *a -= 1; *b += 1; }
}

void box_fix(Box3 *b)
{
	fix_range(&b->x0, &b->x1);
	fix_range(&b->y0, &b->y1);
	fix_range(&b->z0, &b->z1);
}

void box_map(const Box3 *b, float zscale, double x, double y, double z, float out[3])
{
	out[0] = (float)(-1.0 + 2.0 * (x - b->x0) / (b->x1 - b->x0));
	out[1] = (float)(-1.0 + 2.0 * (y - b->y0) / (b->y1 - b->y0));
	out[2] = (float)(zscale * (2.0 * (z - b->z0) / (b->z1 - b->z0) - 1.0));
}

static void put(SurfVertex *v, const float p[3], const float c[3])
{
	v->x = p[0]; v->y = p[1]; v->z = p[2];
	v->r = c[0]; v->g = c[1]; v->b = c[2];
}

// cinta = 2 quads cruzados alrededor del segmento p-q
static int ribbon(const float p[3], const float q[3], float w, const float c[3], SurfVertex *out)
{
	float d[3] = {q[0] - p[0], q[1] - p[1], q[2] - p[2]};
	// dos perpendiculares: u = d x eje menos alineado, t = d x u
	float ax[3] = {0, 0, 0};
	int k = fabsf(d[0]) < fabsf(d[1]) ? (fabsf(d[0]) < fabsf(d[2]) ? 0 : 2) : (fabsf(d[1]) < fabsf(d[2]) ? 1 : 2);
	ax[k] = 1;
	float u[3] = {d[1] * ax[2] - d[2] * ax[1], d[2] * ax[0] - d[0] * ax[2], d[0] * ax[1] - d[1] * ax[0]};
	float t[3] = {d[1] * u[2] - d[2] * u[1], d[2] * u[0] - d[0] * u[2], d[0] * u[1] - d[1] * u[0]};
	float lu = sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]), lt = sqrtf(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]);
	if (lu < 1e-12f || lt < 1e-12f) return 0;
	for (int i = 0; i < 3; i++) { u[i] *= w / lu; t[i] *= w / lt; }
	int n = 0;
	const float *dirs[2] = {u, t};
	float shade[2] = {1.0f, 0.75f};   // las dos cintas con distinto tono: se aprecia el volumen
	for (int s = 0; s < 2; s++) {
		const float *e = dirs[s];
		float cc[3] = {c[0] * shade[s], c[1] * shade[s], c[2] * shade[s]};
		float a[3] = {p[0] - e[0], p[1] - e[1], p[2] - e[2]}, b[3] = {q[0] - e[0], q[1] - e[1], q[2] - e[2]};
		float cq[3] = {q[0] + e[0], q[1] + e[1], q[2] + e[2]}, dp[3] = {p[0] + e[0], p[1] + e[1], p[2] + e[2]};
		put(&out[n++], a, cc); put(&out[n++], b, cc); put(&out[n++], cq, cc);
		put(&out[n++], a, cc); put(&out[n++], cq, cc); put(&out[n++], dp, cc);
	}
	return n;
}

int curve_build(const CurveData *cd, const Box3 *b, float zscale, const float rgb[3], float width,
                SurfVertex *out, int max_verts, int *breaks)
{
	int nv = 0, br = 0;
	float prev[3];
	bool have_prev = false;
	const float jump = 0.5f;   // salto máximo entre puntos consecutivos (en la caja [-1,1])
	for (int i = 0; i < cd->n; i++) {
		if (!cd->ok[i]) { if (have_prev) br++; have_prev = false; continue; }
		float p[3];
		box_map(b, zscale, cd->x[i], cd->y[i], cd->z[i], p);
		// fuera de la caja (rango recortado): se corta
		bool inside = fabsf(p[0]) <= 1.05f && fabsf(p[1]) <= 1.05f && fabsf(p[2]) <= zscale * 1.05f;
		if (!inside) { if (have_prev) br++; have_prev = false; continue; }
		if (have_prev) {
			float dx = p[0] - prev[0], dy = p[1] - prev[1], dz = p[2] - prev[2];
			if (dx * dx + dy * dy + dz * dz > jump * jump) br++;
			else if (nv + 12 <= max_verts) nv += ribbon(prev, p, width, rgb, out + nv);
		}
		memcpy(prev, p, sizeof prev);
		have_prev = true;
	}
	if (breaks) *breaks = br;
	return nv;
}
