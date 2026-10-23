// Curvas paramétricas espaciales (x(t), y(t), z(t)) y caja común de la escena 3D.
// Independiente de la GPU: produce triángulos SurfVertex (cintas cruzadas, porque
// la PICA200 no dibuja líneas).
#ifndef G3_CURVE_H
#define G3_CURVE_H

#include "graph3d/surface.h"

#define CURVE_MAX_PTS 400

typedef struct {
	int n;
	float x[CURVE_MAX_PTS], y[CURVE_MAX_PTS], z[CURVE_MAX_PTS];
	uint8_t ok[CURVE_MAX_PTS];   // punto definido
	int undefined;
} CurveData;

// Caja de la escena (coordenadas matemáticas) que se lleva a [-1,1]^2 x [-zs,zs]
typedef struct { double x0, x1, y0, y1, z0, z1; } Box3;

// Muestrea la curva en n puntos uniformes de [t0,t1]. Devuelve los puntos definidos.
int curve_sample(FxProg *px, FxProg *py, FxProg *pz, double t0, double t1, int n, CurveData *cd);
// Amplía la caja con los puntos definidos de la curva (ejes indicados). Los
// valores extremos aislados no amplían la caja; devuelve true si se recortaron.
// Caja vacía inicial: x0 = +INF, x1 = -INF (y lo mismo en y, z).
bool curve_extend_box(const CurveData *cd, Box3 *b, bool xy, bool z);
// Cintas para los segmentos entre puntos definidos; se corta en saltos mayores que
// 'jump' (fracción del tamaño de la caja). Devuelve el número de vértices.
int curve_build(const CurveData *cd, const Box3 *b, float zscale, const float rgb[3], float width,
                SurfVertex *out, int max_verts, int *breaks);
// Normaliza un punto a la caja de la escena
void box_map(const Box3 *b, float zscale, double x, double y, double z, float out[3]);
// Asegura una caja no degenerada (rangos > 0)
void box_fix(Box3 *b);

#endif
