// Superficies z = f(x,y): muestreo incremental de la malla y construcción de
// triángulos (independiente de la GPU; el render está en render3d.c).
#ifndef G3_SURFACE_H
#define G3_SURFACE_H

#include "core/fexpr.h"

#define SURF_MIN_N 8
#define SURF_MAX_N 64       // 64x64 = 4096 vértices (índices de 16 bits)

typedef struct { double xmin, xmax, ymin, ymax; } SurfDomain;

typedef struct {
	int n;                  // puntos por lado
	int rows_done;          // progreso del muestreo (0..n)
	float z[SURF_MAX_N * SURF_MAX_N];
	// resultado de surf_analyze
	float zlo, zhi;         // rango representado
	float zmin, zmax;       // rango real de los valores finitos
	int undefined;          // puntos no definidos
	int clipped;            // puntos fuera del rango representado
	bool range_clipped;     // se recortaron valores extremos
	bool flat;              // superficie constante
} SurfGrid;

typedef struct {
	float x, y, z;          // posición normalizada en [-1,1]^3 (z hacia arriba = eje "y" de la GPU)
	float r, g, b;          // color con sombreado
} SurfVertex;

typedef struct {
	int nverts, nidx;
	int dropped_tris;       // triángulos omitidos (no definidos, recortados o discontinuos)
} SurfMeshInfo;

void surf_begin(SurfGrid *g, int n);
// Calcula hasta max_rows filas. Devuelve true cuando la malla está completa.
bool surf_step(SurfGrid *g, FxProg *f, const SurfDomain *d, int max_rows);
// Rango robusto y estadísticas (llamar al terminar).
void surf_analyze(SurfGrid *g);
// Construye vértices e índices (triángulos). zscale: altura relativa de la caja.
// Omite triángulos con vértices no definidos/recortados y saltos bruscos.
void surf_build(const SurfGrid *g, float zscale, SurfVertex *v, uint16_t *idx, int max_idx, SurfMeshInfo *info);
// Igual, con un color uniforme 'tint' (RGB 0..1) en lugar de la escala de alturas.
// La normalización usa g->zlo/g->zhi (se pueden fijar a un rango común).
void surf_build_ex(const SurfGrid *g, float zscale, const float *tint, SurfVertex *v, uint16_t *idx, int max_idx, SurfMeshInfo *info);
// Triángulos de un nivel de detalle: step = 1 malla completa, 2 = una de cada dos
// filas/columnas (usa los mismos vértices). Devuelve el número de índices.
int surf_indices(const SurfGrid *g, const SurfVertex *v, float zscale, int step,
                 uint16_t *idx, int max_idx, int *dropped);
// Color de la escala (divergente si el rango incluye 0: azul < 0 < rojo)
void surf_color(float z, float zlo, float zhi, float *r, float *g, float *b);

#endif
