#include "graph3d/surface.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

void surf_begin(SurfGrid *g, int n)
{
	if (n < SURF_MIN_N) n = SURF_MIN_N;
	if (n > SURF_MAX_N) n = SURF_MAX_N;
	g->n = n;
	g->rows_done = 0;
	g->undefined = g->clipped = 0;
	g->range_clipped = g->flat = false;
	g->zlo = -1; g->zhi = 1;
	g->zmin = g->zmax = 0;
}

bool surf_step(SurfGrid *g, FxProg *f, const SurfDomain *d, int max_rows)
{
	int n = g->n;
	for (int k = 0; k < max_rows && g->rows_done < n; k++) {
		int j = g->rows_done;
		double y = d->ymin + (d->ymax - d->ymin) * j / (n - 1);
		for (int i = 0; i < n; i++) {
			double x = d->xmin + (d->xmax - d->xmin) * i / (n - 1);
			double z = fx_eval(f, x, y);
			g->z[j * n + i] = (isfinite(z) && fabs(z) < 1e30) ? (float)z : NAN;
		}
		g->rows_done++;
	}
	return g->rows_done >= n;
}

static int cmpf(const void *a, const void *b)
{
	float x = *(const float *)a, y = *(const float *)b;
	return x < y ? -1 : x > y;
}

void surf_analyze(SurfGrid *g)
{
	int n = g->n, cnt = 0;
	static float tmp[SURF_MAX_N * SURF_MAX_N];
	for (int i = 0; i < n * n; i++)
		if (isfinite(g->z[i])) tmp[cnt++] = g->z[i];
	g->undefined = n * n - cnt;
	g->clipped = 0;
	g->range_clipped = false;
	if (cnt == 0) { g->zlo = -1; g->zhi = 1; g->flat = true; return; }
	qsort(tmp, cnt, sizeof(float), cmpf);
	g->zmin = tmp[0];
	g->zmax = tmp[cnt - 1];
	float p05 = tmp[(int)(0.05 * (cnt - 1))], p95 = tmp[(int)(0.95 * (cnt - 1))];
	float lo = g->zmin, hi = g->zmax;
	// valores extremos aislados (p.ej. cerca de una asíntota): se recorta el rango
	if (p95 - p05 > 0 && (hi - lo) > 20.0f * (p95 - p05)) {
		float span = p95 - p05;
		lo = p05 - 0.5f * span;
		hi = p95 + 0.5f * span;
		if (lo < g->zmin) lo = g->zmin;
		if (hi > g->zmax) hi = g->zmax;
		g->range_clipped = true;
	}
	if (hi - lo < 1e-9f * fmaxf(1.0f, fabsf(hi))) {
		g->flat = true;
		lo -= 1; hi += 1;
	} else g->flat = false;
	g->zlo = lo;
	g->zhi = hi;
	for (int i = 0; i < cnt; i++) if (tmp[i] < lo || tmp[i] > hi) g->clipped++;
}

void surf_color(float z, float zlo, float zhi, float *r, float *g, float *b)
{
	if (zlo < 0 && zhi > 0) {
		// divergente: negativo azul, cero blanco-verdoso, positivo naranja/rojo
		if (z < 0) {
			float t = z / zlo;  // 0..1
			if (t > 1) t = 1;
			*r = 0.85f - 0.75f * t; *g = 0.90f - 0.55f * t; *b = 0.85f + 0.15f * t;
		} else {
			float t = z / zhi;
			if (t > 1) t = 1;
			*r = 0.85f + 0.15f * t; *g = 0.90f - 0.60f * t; *b = 0.75f - 0.65f * t;
		}
		return;
	}
	// secuencial (viridis simplificado)
	float t = (z - zlo) / (zhi - zlo);
	if (t < 0) t = 0;
	if (t > 1) t = 1;
	*r = 0.27f + t * (0.99f - 0.27f) * t;
	*g = 0.00f + 0.20f + t * 0.70f;
	*b = 0.33f + 0.25f * sinf(3.14159f * t) - 0.2f * t;
}

void surf_build(const SurfGrid *g, float zscale, SurfVertex *v, uint16_t *idx, int max_idx, SurfMeshInfo *info)
{
	surf_build_ex(g, zscale, NULL, v, idx, max_idx, info);
}

void surf_build_ex(const SurfGrid *g, float zscale, const float *tint, SurfVertex *v, uint16_t *idx, int max_idx, SurfMeshInfo *info)
{
	int n = g->n;
	float zlo = g->zlo, zhi = g->zhi, zs = zhi - zlo;
	memset(info, 0, sizeof *info);
	// posiciones
	for (int j = 0; j < n; j++)
		for (int i = 0; i < n; i++) {
			int k = j * n + i;
			float z = g->z[k];
			SurfVertex *p = &v[k];
			p->x = -1.0f + 2.0f * i / (n - 1);
			p->y = -1.0f + 2.0f * j / (n - 1);
			float zz = isfinite(z) ? z : 0.5f * (zlo + zhi);
			if (zz < zlo) zz = zlo;
			if (zz > zhi) zz = zhi;
			p->z = zscale * (2.0f * (zz - zlo) / zs - 1.0f);
			if (tint) { p->r = tint[0]; p->g = tint[1]; p->b = tint[2]; }
			else surf_color(zz, zlo, zhi, &p->r, &p->g, &p->b);
		}
	// sombreado difuso por vértice (normal por diferencias centrales), dos caras
	const float lx = 0.4f, ly = -0.5f, lz = 0.77f;
	for (int j = 0; j < n; j++)
		for (int i = 0; i < n; i++) {
			int k = j * n + i;
			int i0 = i > 0 ? i - 1 : i, i1 = i < n - 1 ? i + 1 : i;
			int j0 = j > 0 ? j - 1 : j, j1 = j < n - 1 ? j + 1 : j;
			float dzx = (v[j * n + i1].z - v[j * n + i0].z) / (v[j * n + i1].x - v[j * n + i0].x);
			float dzy = (v[j1 * n + i].z - v[j0 * n + i].z) / (v[j1 * n + i].y - v[j0 * n + i].y);
			float nx = -dzx, ny = -dzy, nz = 1.0f;
			float len = sqrtf(nx * nx + ny * ny + nz * nz);
			float d = fabsf((nx * lx + ny * ly + nz * lz) / len);
			float sh = 0.45f + 0.55f * d;
			v[k].r *= sh; v[k].g *= sh; v[k].b *= sh;
		}
	info->nverts = n * n;
	info->nidx = surf_indices(g, v, zscale, 1, idx, max_idx, &info->dropped_tris);
}

int surf_indices(const SurfGrid *g, const SurfVertex *v, float zscale, int step,
                 uint16_t *idx, int max_idx, int *dropped)
{
	int n = g->n, ni = 0, drop = 0;
	if (step < 1) step = 1;
	// salto vertical máximo dentro de una celda (crece con el tamaño de la celda)
	float jump = 0.6f * 2.0f * zscale * (float)step;
	for (int j = 0; j < n - 1; j += step)
		for (int i = 0; i < n - 1; i += step) {
			int i1 = i + step < n ? i + step : n - 1, j1 = j + step < n ? j + step : n - 1;
			int a = j * n + i, b = j * n + i1, c = j1 * n + i, d = j1 * n + i1;
			int tris[2][3] = {{a, b, d}, {a, d, c}};
			for (int t = 0; t < 2; t++) {
				int p = tris[t][0], q = tris[t][1], r = tris[t][2];
				bool good = true;
				for (int s = 0; s < 3 && good; s++) {
					float z = g->z[tris[t][s]];
					good = isfinite(z) && z >= g->zlo && z <= g->zhi;
				}
				if (good) {
					float mn = fminf(v[p].z, fminf(v[q].z, v[r].z));
					float mx = fmaxf(v[p].z, fmaxf(v[q].z, v[r].z));
					if (mx - mn > jump) good = false;
				}
				if (!good || ni + 3 > max_idx) { drop++; continue; }
				idx[ni++] = (uint16_t)p;
				idx[ni++] = (uint16_t)q;
				idx[ni++] = (uint16_t)r;
			}
		}
	if (dropped) *dropped = drop;
	return ni;
}
