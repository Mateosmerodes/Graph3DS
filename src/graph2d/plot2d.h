// Muestreo de funciones y = f(x) para la representación 2D (independiente de la GPU).
#ifndef G3_PLOT2D_H
#define G3_PLOT2D_H

#include "core/fexpr.h"

typedef struct { double xmin, xmax, ymin, ymax; } View2D;

typedef struct { float x, y; } PlotPt;   // coordenadas de pantalla; x = NaN -> corte de línea

#define PLOT_MAX_PTS 3000

typedef struct {
	int n;
	PlotPt pts[PLOT_MAX_PTS];
	int defined;        // columnas con valor definido
	int undefined;      // columnas sin valor (fuera del dominio)
	int breaks;         // discontinuidades detectadas
	bool truncated;     // se agotó el presupuesto de trabajo o de puntos
	long evals;
} PlotTrace;

void view_reset(View2D *v, int w, int h);           // [-10,10] en x, y con la misma escala
void view_zoom(View2D *v, double factor, double cx, double cy);   // factor < 1 acerca
void view_pan_px(View2D *v, double dx_px, double dy_px, int w, int h);
bool view_valid(const View2D *v);                    // rangos finitos y no degenerados
static inline double view_sx(const View2D *v, double x, int w) { return (x - v->xmin) / (v->xmax - v->xmin) * w; }
static inline double view_sy(const View2D *v, double y, int h) { return (v->ymax - y) / (v->ymax - v->ymin) * h; }
static inline double view_wx(const View2D *v, double sx, int w) { return v->xmin + sx / w * (v->xmax - v->xmin); }
static inline double view_wy(const View2D *v, double sy, int h) { return v->ymax - sy / h * (v->ymax - v->ymin); }

// Muestrea la función en w+1 columnas con refinamiento adaptativo:
//  - subdivide donde la curva cambia mucho en pantalla (hasta 6 niveles);
//  - corta la línea en saltos que no se resuelven al refinar (asíntotas, saltos);
//  - aproxima el borde del dominio cuando la función deja de estar definida.
// budget: evaluaciones máximas (protege la tasa de refresco).
void plot_sample(FxProg *f, const View2D *v, int w, int h, long budget, PlotTrace *out);

// Paso "bonito" (1, 2, 5 x 10^k) para unas ~target divisiones del rango
double nice_step(double range, int target);

#endif
