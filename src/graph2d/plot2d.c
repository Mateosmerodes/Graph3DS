#include "graph2d/plot2d.h"
#include <math.h>
#include <string.h>

#define MAX_DEPTH 6

void view_reset(View2D *v, int w, int h)
{
	v->xmin = -10;
	v->xmax = 10;
	double half = 10.0 * h / w;
	v->ymin = -half;
	v->ymax = half;
}

bool view_valid(const View2D *v)
{
	double dx = v->xmax - v->xmin, dy = v->ymax - v->ymin;
	return isfinite(v->xmin) && isfinite(v->xmax) && isfinite(v->ymin) && isfinite(v->ymax) &&
	       dx > 1e-9 * fmax(1.0, fabs(v->xmin)) && dy > 1e-9 * fmax(1.0, fabs(v->ymin)) &&
	       dx < 1e12 && dy < 1e12;
}

void view_zoom(View2D *v, double factor, double cx, double cy)
{
	View2D n = {
		cx + (v->xmin - cx) * factor, cx + (v->xmax - cx) * factor,
		cy + (v->ymin - cy) * factor, cy + (v->ymax - cy) * factor,
	};
	if (view_valid(&n)) *v = n;   // límites de zoom: se ignora un zoom degenerado
}

void view_pan_px(View2D *v, double dx_px, double dy_px, int w, int h)
{
	double dx = dx_px / w * (v->xmax - v->xmin);
	double dy = dy_px / h * (v->ymax - v->ymin);
	View2D n = {v->xmin + dx, v->xmax + dx, v->ymin + dy, v->ymax + dy};
	if (view_valid(&n)) *v = n;
}

double nice_step(double range, int target)
{
	if (!(range > 0) || target < 1) return 1;
	double raw = range / target;
	double mag = pow(10.0, floor(log10(raw)));
	double r = raw / mag;
	double s = r < 1.5 ? 1 : r < 3.5 ? 2 : r < 7.5 ? 5 : 10;
	return s * mag;
}

typedef struct {
	FxProg *f;
	const View2D *v;
	int w, h;
	long budget;
	PlotTrace *t;
	bool open;      // hay una polilínea abierta
} S;

static double ev(S *s, double x)
{
	s->t->evals++;
	s->budget--;
	return fx_eval(s->f, x, 0);
}

static float clampy(S *s, double sy)
{
	// limita valores enormes: los puntos muy fuera de pantalla no se ven igualmente
	double lo = -4.0 * s->h, hi = 5.0 * s->h;
	return (float)(sy < lo ? lo : sy > hi ? hi : sy);
}

static void put(S *s, double x, double y)
{
	PlotTrace *t = s->t;
	if (t->n >= PLOT_MAX_PTS - 1) { t->truncated = true; return; }
	t->pts[t->n].x = (float)view_sx(s->v, x, s->w);
	t->pts[t->n].y = clampy(s, view_sy(s->v, y, s->h));
	t->n++;
	s->open = true;
}

static void brk(S *s)
{
	PlotTrace *t = s->t;
	if (!s->open) return;
	if (t->n >= PLOT_MAX_PTS - 1) { t->truncated = true; return; }
	t->pts[t->n].x = NAN;
	t->pts[t->n].y = NAN;
	t->n++;
	s->open = false;
}

// localiza el borde del dominio entre xa (definido) y xb (no definido)
static void edge(S *s, double xa, double ya, double xb, bool a_first)
{
	for (int i = 0; i < 10 && s->budget > 0; i++) {
		double xm = 0.5 * (xa + xb), ym = ev(s, xm);
		if (isfinite(ym)) { xa = xm; ya = ym; } else xb = xm;
	}
	(void)a_first;
	put(s, xa, ya);
}

// Une (x0,y0)-(x1,y1) refinando; decide si hay discontinuidad.
static void segment(S *s, double x0, double y0, double x1, double y1, int depth)
{
	double sy0 = view_sy(s->v, y0, s->h), sy1 = view_sy(s->v, y1, s->h);
	double dy = fabs(sy1 - sy0);
	// ambos puntos muy por encima o por debajo de la pantalla: no hace falta detalle
	bool off = (sy0 < -s->h && sy1 < -s->h) || (sy0 > 2.0 * s->h && sy1 > 2.0 * s->h);
	if (dy <= 2.0 || off || s->budget <= 0) {
		put(s, x1, y1);
		return;
	}
	if (depth >= MAX_DEPTH) {
		// tras 6 subdivisiones el intervalo mide 1/64 de píxel: un salto de más de
		// 8 px ahí implica pendiente > 512 px/px -> se trata como discontinuidad
		if (dy > 8.0) {
			s->t->breaks++;
			brk(s);
			put(s, x1, y1);
		} else {
			put(s, x1, y1);
		}
		return;
	}
	double xm = 0.5 * (x0 + x1), ym = ev(s, xm);
	if (!isfinite(ym)) {
		// hueco en el dominio dentro del intervalo
		edge(s, x0, y0, xm, true);
		brk(s);
		s->t->breaks++;
		// reanudar desde el otro lado
		double xa = x1, xb = xm, ya = y1;
		for (int i = 0; i < 10 && s->budget > 0; i++) {
			double xx = 0.5 * (xa + xb), yy = ev(s, xx);
			if (isfinite(yy)) { xa = xx; ya = yy; } else xb = xx;
		}
		put(s, xa, ya);
		put(s, x1, y1);
		return;
	}
	// cambio de signo con magnitudes enormes alrededor del punto medio: asíntota
	segment(s, x0, y0, xm, ym, depth + 1);
	segment(s, xm, ym, x1, y1, depth + 1);
}

void plot_sample(FxProg *f, const View2D *v, int w, int h, long budget, PlotTrace *out)
{
	memset(out, 0, sizeof *out);
	S s = {f, v, w, h, budget, out, false};
	if (!view_valid(v) || w < 2 || h < 2) return;
	double dx = (v->xmax - v->xmin) / w;
	double xp = v->xmin, yp = ev(&s, xp);
	bool pdef = isfinite(yp);
	if (pdef) { put(&s, xp, yp); out->defined++; } else out->undefined++;
	for (int i = 1; i <= w; i++) {
		if (s.budget <= 0) { out->truncated = true; break; }
		double x = v->xmin + dx * i, y = ev(&s, x);
		bool def = isfinite(y);
		if (def) out->defined++; else out->undefined++;
		if (def && pdef) segment(&s, xp, yp, x, y, 0);
		else if (def && !pdef) {
			// entra en el dominio: aproximar el borde por la izquierda
			double xa = x, ya = y, xb = xp;
			for (int k = 0; k < 10 && s.budget > 0; k++) {
				double xm = 0.5 * (xa + xb), ym = ev(&s, xm);
				if (isfinite(ym)) { xa = xm; ya = ym; } else xb = xm;
			}
			brk(&s);
			put(&s, xa, ya);
			put(&s, x, y);
		} else if (!def && pdef) {
			edge(&s, xp, yp, x, true);
			brk(&s);
			out->breaks++;
		}
		xp = x; yp = y; pdef = def;
	}
	brk(&s);
	if (out->n > 0 && isnan(out->pts[out->n - 1].x)) out->n--;   // sin corte final
}
