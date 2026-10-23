#include "math/area.h"
#include "core/fexpr.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

double area_fx(void *prog, double x, G3Err *err)
{
	(void)err;
	return fx_eval((FxProg *)prog, x, 0);
}

// h(x) = f(x) - g(x) con presupuesto de evaluaciones
typedef struct {
	RealFn f, g;
	void *uf, *ug;
	long evals;
	bool absval;
} Diff;

static double diff_fn(void *ud, double x, G3Err *err)
{
	Diff *d = ud;
	if (++d->evals > AREA_EVAL_BUDGET) { *err = E_LIMIT; return NAN; }
	double v = d->f(d->uf, x, err);
	if (*err) return NAN;
	if (d->g) {
		double w = d->g(d->ug, x, err);
		if (*err) return NAN;
		v -= w;
	}
	return d->absval ? fabs(v) : v;
}

// h(x) con extensión continua en puntos aislados sin valor (sin(x)/x en 0): si h no
// está definida en x pero sí a ambos lados con valores casi iguales, se usa la media.
static double diff_fn_ext(void *ud, double x, G3Err *err)
{
	double v = diff_fn(ud, x, err);
	if (isfinite(v) || *err) return v;
	double e = 1e-7 * fmax(1.0, fabs(x));
	double l = diff_fn(ud, x - e, err), r = diff_fn(ud, x + e, err);
	if (*err || !isfinite(l) || !isfinite(r)) return v;
	if (fabs(l - r) <= 1e-5 * fmax(1.0, fmax(fabs(l), fabs(r)))) return 0.5 * (l + r);
	return v;
}

static int cmpd(const void *a, const void *b)
{
	double x = *(const double *)a, y = *(const double *)b;
	return x < y ? -1 : x > y;
}

#define AREA_MAX_CUTS 512       // intersecciones internas que separan tramos

static int find_x(Diff *d, double a, double b, double *xs, int max, unsigned *flags, G3Err *err)
{
	unsigned nf = 0;
	static double tmp[AREA_MAX_CUTS + 1];
	int lim = max < AREA_MAX_CUTS ? max : AREA_MAX_CUTS;
	// muestreo más fino si se buscan muchos cortes (oscilaciones rápidas)
	int ns = lim > AREA_MAX_X ? 2000 : 400;
	int n = nd_find_roots(diff_fn, d, a, b, ns, 1e-13, 200, tmp, lim + 1, &nf, err);
	if (n > lim) { n = lim; *flags |= AREA_MANY_X; }
	if (nf & NR_SUSPECT_POLE) *flags |= AREA_POLE;
	qsort(tmp, n, sizeof(double), cmpd);
	// sin repetidos (raíces muy próximas)
	int m = 0;
	double scale = fmax(1.0, fmax(fabs(a), fabs(b)));
	for (int i = 0; i < n; i++)
		if (m == 0 || tmp[i] - xs[m - 1] > 1e-9 * scale) xs[m++] = tmp[i];
	// f = g en un tramo: muchísimos ceros exactos
	if (*flags & AREA_MANY_X) {
		int zeros = 0;
		G3Err e = E_OK;
		for (int i = 0; i <= 16; i++) if (diff_fn(d, a + (b - a) * i / 16, &e) == 0) zeros++;
		if (zeros >= 8) *flags |= AREA_EQUAL;
	}
	return m;
}

int area_intersections(RealFn f, void *uf, RealFn g, void *ug, double a, double b,
                       double *xs, int max, unsigned *flags, G3Err *err)
{
	Diff d = {f, g, uf, ug, 0, false};
	*flags = 0;
	*err = E_OK;
	if (a > b) { double t = a; a = b; b = t; }
	if (!(a < b) || !isfinite(a) || !isfinite(b)) { *err = E_DOMAIN; return 0; }
	return find_x(&d, a, b, xs, max, flags, err);
}

G3Err area_between(RealFn f, void *uf, RealFn g, void *ug, double a, double b, double tol, AreaResult *r)
{
	memset(r, 0, sizeof *r);
	double sign = 1;
	if (a > b) { double t = a; a = b; b = t; sign = -1; }
	r->a = a;
	r->b = b;
	if (!isfinite(a) || !isfinite(b)) { r->why = "l\xC3\xADmites no finitos"; return E_DOMAIN; }
	if (a == b) return E_OK;
	if (tol <= 0) tol = 1e-10;
	Diff d = {f, g, uf, ug, 0, false};
	G3Err e = E_OK;
	static double all[AREA_MAX_CUTS];
	int nall = find_x(&d, a, b, all, AREA_MAX_CUTS, &r->flags, &e);
	if (e) { r->why = e == E_LIMIT ? "demasiado costoso (l\xC3\xADmite de trabajo)" : "error al evaluar"; r->evals = (int)d.evals; return e; }
	// se informan las primeras AREA_MAX_X; todas separan tramos
	r->nx = nall < AREA_MAX_X ? nall : AREA_MAX_X;
	memcpy(r->xs, all, r->nx * sizeof(double));
	if (nall > AREA_MAX_X) r->flags |= AREA_MANY_X;
	// tramos: [a, x1], [x1, x2], ..., [xn, b]; en cada uno f - g no cambia de signo
	static double cuts[AREA_MAX_CUTS + 2];
	int nc = 0;
	cuts[nc++] = a;
	for (int i = 0; i < nall; i++)
		if (all[i] > cuts[nc - 1] && all[i] < b) cuts[nc++] = all[i];
	cuts[nc++] = b;
	double tot = 0, ab = 0, err = 0;
	for (int i = 0; i + 1 < nc; i++) {
		double p = cuts[i], q = cuts[i + 1];
		if (!(q > p)) continue;
		NumResult nr;
		d.absval = false;
		e = nd_integrate(diff_fn_ext, &d, p, q, tol, 128, &nr);
		if (!e) {
			tot += nr.value;
			err += nr.error;
			if (nr.flags & NR_LOW_PRECISION) r->flags |= AREA_LOW_PREC;
			// área del tramo: |∫h| si h no cambia de signo; si se escapó alguna
			// intersección, ∫|h| la corrige (la integral de |h| es la correcta siempre)
			NumResult na;
			d.absval = true;
			e = nd_integrate(diff_fn_ext, &d, p, q, tol, 128, &na);
			if (!e) {
				ab += na.value;
				if (na.flags & NR_LOW_PRECISION) r->flags |= AREA_LOW_PREC;
			}
		}
		if (e) {
			r->evals = (int)d.evals;
			if (e == E_LIMIT || d.evals > AREA_EVAL_BUDGET) { r->why = "demasiado costoso (l\xC3\xADmite de trabajo)"; return E_LIMIT; }
			// ¿puntos sueltos sin valor (asíntota, x/x) o un tramo entero sin definir?
			if (e == E_NONFINITE || e == E_NOCONV) {
				int bad = 0, big = 0;
				G3Err he = E_OK;
				d.absval = true;
				for (int k = 0; k <= 200; k++) {
					double v = diff_fn(&d, p + (q - p) * (k + 0.5) / 201.0, &he);
					if (!isfinite(v)) bad++;
					else if (v > 1e6) big++;
				}
				if (bad <= 2 && (big > 0 || e == E_NOCONV || bad > 0)) r->flags |= AREA_POLE;
			}
			r->why = (r->flags & AREA_POLE) ? "hay una as\xC3\xADntota en el intervalo (la integral diverge o no existe)" :
			         e == E_NONFINITE ? "f o g no est\xC3\xA1 definida en parte del intervalo" :
			         e == E_NOCONV ? "la integral no converge (posible as\xC3\xADntota)" : "error al evaluar";
			return e;
		}
		r->pieces++;
	}
	r->integral = sign * tot;
	r->area = ab;
	r->err = err;
	r->evals = (int)d.evals;
	return E_OK;
}
