#include "math/numeric.h"
#include <math.h>
#include <string.h>

#define EVAL(x) (r->evals++, f(ud, (x), &herr))

// ---------------------------------------------------------------- derivada

G3Err nd_derivative(RealFn f, void *ud, double x, NumResult *r)
{
	memset(r, 0, sizeof *r);
	r->method = "Ridders (Richardson)";
	G3Err herr = E_OK;
	if (!isfinite(x)) { r->why = "punto no finito"; return E_DOMAIN; }
	double f0 = EVAL(x);
	if (herr) return herr;
	if (!isfinite(f0)) { r->why = "f no definida en el punto"; return E_DOMAIN; }

	// derivadas laterales para detectar puntos angulosos / saltos
	double hs = 1e-6 * fmax(1.0, fabs(x));
	double fl = EVAL(x - hs), fr = EVAL(x + hs);
	if (herr) return herr;
	if (!isfinite(fl) || !isfinite(fr)) { r->why = "f no definida cerca del punto"; return E_DOMAIN; }
	double dl = (f0 - fl) / hs, dr = (fr - f0) / hs;
	if (fabs(dl - dr) > 1e-2 * fmax(1.0, fmax(fabs(dl), fabs(dr)))) {
		r->why = "no derivable (derivadas laterales distintas)";
		return E_DOMAIN;
	}

	// Ridders: tabla de Neville con h decreciente
	enum { NTAB = 10 };
	const double CON = 1.4, CON2 = CON * CON, SAFE = 2.0;
	double a[NTAB][NTAB];
	double h = 0.05 * fmax(1.0, fabs(x));
	double err = INFINITY, ans = NAN;
	double fp = EVAL(x + h), fm = EVAL(x - h);
	if (herr) return herr;
	a[0][0] = (fp - fm) / (2.0 * h);
	for (int i = 1; i < NTAB; i++) {
		h /= CON;
		fp = EVAL(x + h); fm = EVAL(x - h);
		if (herr) return herr;
		a[0][i] = (fp - fm) / (2.0 * h);
		double fac = CON2;
		for (int j = 1; j <= i; j++) {
			a[j][i] = (a[j - 1][i] * fac - a[j - 1][i - 1]) / (fac - 1.0);
			fac *= CON2;
			double e = fmax(fabs(a[j][i] - a[j - 1][i]), fabs(a[j][i] - a[j - 1][i - 1]));
			if (isfinite(a[j][i]) && e <= err) { err = e; ans = a[j][i]; }
		}
		if (isfinite(a[i][i]) && isfinite(a[i - 1][i - 1]) &&
		    fabs(a[i][i] - a[i - 1][i - 1]) >= SAFE * err) break;
	}
	r->iters = NTAB;
	if (!isfinite(ans)) { r->why = "no converge"; return E_NOCONV; }
	r->value = ans;
	r->error = err;
	if (err > 1e-6 * fmax(1.0, fabs(ans))) r->flags |= NR_LOW_PRECISION;
	if (err > 1e-2 * fmax(1.0, fabs(ans))) { r->why = "estimacion inestable"; return E_NOCONV; }
	return E_OK;
}

// ---------------------------------------------------------------- integral

static const double xgk[8] = {
	0.991455371120812639206854697526329, 0.949107912342758524526189684047851,
	0.864864423359769072789712788640926, 0.741531185599394439863864773280788,
	0.586087235467691130294144845693013, 0.405845151377397166906606412076961,
	0.207784955007898467600689403773245, 0.000000000000000000000000000000000};
static const double wgk[8] = {
	0.022935322010529224963732008058970, 0.063092092629978553290700663189204,
	0.104790010322250183839876322541518, 0.140653259715525918745189590510238,
	0.169004726639267902826583426598550, 0.190350578064785409913256402421014,
	0.204432940075298892414161999234649, 0.209482141084727828012999174891714};
static const double wg[4] = {
	0.129484966168869693270611432679082, 0.279705391489276667901467771423780,
	0.381830050505118944950369775488975, 0.417959183673469387755102040816327};

typedef struct { double a, b, val, err; } Seg;

static G3Err gk15(RealFn f, void *ud, double a, double b, Seg *s, int *evals)
{
	G3Err herr = E_OK;
	double c = 0.5 * (a + b), h = 0.5 * (b - a);
	double fc = f(ud, c, &herr);
	(*evals)++;
	double rk = fc * wgk[7], rg = fc * wg[3];
	for (int j = 0; j < 7; j++) {
		double dx = h * xgk[j];
		double f1 = f(ud, c - dx, &herr), f2 = f(ud, c + dx, &herr);
		*evals += 2;
		if (herr) return herr;
		if (!isfinite(f1) || !isfinite(f2)) return E_NONFINITE;
		rk += wgk[j] * (f1 + f2);
		if (j % 2 == 1) rg += wg[j / 2] * (f1 + f2);
	}
	if (herr) return herr;
	if (!isfinite(fc)) return E_NONFINITE;
	s->a = a; s->b = b;
	s->val = rk * h;
	s->err = fabs((rk - rg) * h);
	return E_OK;
}

G3Err nd_integrate(RealFn f, void *ud, double a, double b, double tol, int maxsub, NumResult *r)
{
	memset(r, 0, sizeof *r);
	r->method = "Gauss-Kronrod 7-15 adaptativo";
	if (!isfinite(a) || !isfinite(b)) { r->why = "limites no finitos"; return E_DOMAIN; }
	if (a == b) return E_OK;
	double sign = 1;
	if (a > b) { double t = a; a = b; b = t; sign = -1; }
	if (maxsub > 256) maxsub = 256;
	if (maxsub < 1) maxsub = 1;
	static Seg segs[256];
	int n = 1;
	G3Err e = gk15(f, ud, a, b, &segs[0], &r->evals);
	if (e) { r->why = e == E_NONFINITE ? "integrando no finito" : "error al evaluar"; return e; }
	while (1) {
		double tot = 0, terr = 0;
		int worst = 0;
		for (int i = 0; i < n; i++) {
			tot += segs[i].val;
			terr += segs[i].err;
			if (segs[i].err > segs[worst].err) worst = i;
		}
		r->value = sign * tot;
		r->error = terr;
		r->iters = n;
		if (terr <= fmax(tol, tol * fabs(tot))) return E_OK;
		if (n >= maxsub) {
			r->flags |= NR_LOW_PRECISION | NR_MAXITER;
			if (terr <= 1e-4 * fmax(1.0, fabs(tot))) return E_OK;   // aceptable, marcado
			r->why = "no converge (posible singularidad)";
			return E_NOCONV;
		}
		Seg w = segs[worst];
		double m = 0.5 * (w.a + w.b);
		if (m <= w.a || m >= w.b) {   // intervalo agotado en doble precisión
			r->flags |= NR_LOW_PRECISION;
			r->why = "singularidad no integrable";
			return E_NOCONV;
		}
		Seg s1, s2;
		e = gk15(f, ud, w.a, m, &s1, &r->evals);
		if (!e) e = gk15(f, ud, m, w.b, &s2, &r->evals);
		if (e) { r->why = e == E_NONFINITE ? "integrando no finito" : "error al evaluar"; return e; }
		segs[worst] = s1;
		segs[n++] = s2;
	}
}

// ---------------------------------------------------------------- raíces

G3Err nd_bisect(RealFn f, void *ud, double a, double b, double tol, int maxit, NumResult *r)
{
	memset(r, 0, sizeof *r);
	r->method = "biseccion";
	G3Err herr = E_OK;
	if (!(a < b)) { double t = a; a = b; b = t; }
	double fa = EVAL(a), fb = EVAL(b);
	if (herr) return herr;
	if (!isfinite(fa) || !isfinite(fb)) { r->why = "f no definida en un extremo"; return E_DOMAIN; }
	if (fa == 0) { r->value = a; return E_OK; }
	if (fb == 0) { r->value = b; return E_OK; }
	if ((fa > 0) == (fb > 0)) { r->why = "sin cambio de signo en [a,b]"; return E_NOCONV; }
	double m = a, fm = 0;
	for (int i = 0; i < maxit; i++) {
		m = 0.5 * (a + b);
		fm = EVAL(m);
		if (herr) return herr;
		r->iters = i + 1;
		if (!isfinite(fm)) { r->why = "f no definida en el intervalo"; r->flags |= NR_SUSPECT_POLE; return E_DOMAIN; }
		if (fm == 0 || 0.5 * (b - a) <= tol * fmax(1.0, fabs(m))) break;
		if ((fm > 0) == (fa > 0)) { a = m; fa = fm; } else { b = m; fb = fm; }
		if (i == maxit - 1) r->flags |= NR_MAXITER;
	}
	r->value = m;
	r->error = 0.5 * (b - a);
	// un cambio de signo con |f| enorme cerca del punto indica un polo, no una raíz
	if (fabs(fm) > 1e-6 * fmax(1.0, fmax(fabs(fa), fabs(fb))) && fabs(fm) > 1e3) {
		r->flags |= NR_SUSPECT_POLE;
		r->why = "discontinuidad (polo), no raiz";
		return E_NOCONV;
	}
	if (r->flags & NR_MAXITER) { r->why = "iteraciones maximas"; return E_NOCONV; }
	return E_OK;
}

G3Err nd_newton(RealFn f, void *ud, double x, double tol, int maxit, NumResult *r)
{
	memset(r, 0, sizeof *r);
	r->method = "Newton-Raphson";
	G3Err herr = E_OK;
	if (!isfinite(x)) { r->why = "valor inicial no finito"; return E_DOMAIN; }
	double last_dx = INFINITY;
	for (int i = 0; i < maxit; i++) {
		double fx = EVAL(x);
		if (herr) return herr;
		r->iters = i + 1;
		if (!isfinite(fx)) { r->why = "f no definida en una iteracion"; return E_NOCONV; }
		if (fx == 0) { r->value = x; r->error = 0; return E_OK; }
		// paso de la derivada numérica: se reduce con el último paso de Newton
		// para no "saltar" por encima de raíces múltiples (convergencia lineal)
		double h = 1e-7 * fmax(1.0, fabs(x));
		if (isfinite(last_dx)) h = fmin(h, fmax(1e-3 * fabs(last_dx), 1e-13 * fmax(1.0, fabs(x))));
		double d = (EVAL(x + h) - EVAL(x - h)) / (2 * h);
		if (herr) return herr;
		if (!isfinite(d) || fabs(d) < 1e-300) { r->why = "derivada nula o no definida"; return E_NOCONV; }
		double dx = fx / d;
		last_dx = dx;
		x -= dx;
		if (!isfinite(x) || fabs(x) > 1e15) { r->why = "diverge"; return E_NOCONV; }
		if (fabs(dx) <= tol * fmax(1.0, fabs(x))) {
			double fx2 = EVAL(x);
			if (herr) return herr;
			r->value = x;
			r->error = fabs(dx);
			if (!isfinite(fx2) || fabs(fx2) > 1e-6 * fmax(1.0, fabs(fx))) {
				r->why = "converge a un punto que no anula f";
				return E_NOCONV;
			}
			return E_OK;
		}
	}
	r->flags |= NR_MAXITER;
	r->value = x;
	r->why = "no converge (iteraciones maximas)";
	return E_NOCONV;
}

static void add_root(double x, double *roots, int *n, int maxroots, double scale)
{
	for (int i = 0; i < *n; i++)
		if (fabs(roots[i] - x) <= 1e-7 * fmax(1.0, scale)) return;
	if (*n < maxroots) {
		// inserción ordenada
		int i = *n;
		while (i > 0 && roots[i - 1] > x) { roots[i] = roots[i - 1]; i--; }
		roots[i] = x;
		(*n)++;
	}
}

int nd_find_roots(RealFn f, void *ud, double a, double b, int n, double tol, int maxit,
                  double *roots, int maxroots, unsigned *flags, G3Err *err)
{
	int found = 0;
	*flags = 0;
	*err = E_OK;
	if (!(a < b) || !isfinite(a) || !isfinite(b)) { *err = E_DOMAIN; return 0; }
	if (n < 4) n = 4;
	if (n > 2000) n = 2000;
	double scale = fmax(fabs(a), fabs(b));
	double h = (b - a) / n;
	G3Err herr = E_OK;
	double xp = a, fp = f(ud, a, &herr);
	double xpp = NAN, fpp = NAN;
	if (herr) { *err = herr; return 0; }
	if (fp == 0) add_root(a, roots, &found, maxroots, scale);
	for (int i = 1; i <= n; i++) {
		double x = a + h * i;
		double fx = f(ud, x, &herr);
		if (herr) { *err = herr; return found; }
		if (fx == 0) add_root(x, roots, &found, maxroots, scale);
		if (isfinite(fx) && isfinite(fp) && fx != 0 && fp != 0 && ((fx > 0) != (fp > 0))) {
			NumResult r;
			G3Err e = nd_bisect(f, ud, xp, x, tol, maxit, &r);
			if (e == E_OK) {
				// pulido con Newton si mejora sin salir del subintervalo
				NumResult rn;
				if (nd_newton(f, ud, r.value, tol, 20, &rn) == E_OK && rn.value >= xp && rn.value <= x)
					r.value = rn.value;
				add_root(r.value, roots, &found, maxroots, scale);
			} else if (r.flags & NR_SUSPECT_POLE) {
				*flags |= NR_SUSPECT_POLE;
			} else if (e != E_NOCONV) {
				*err = e;
				return found;
			}
		}
		// mínimo local de |f| cerca de cero: posible raíz doble (sin cambio de signo)
		if (isfinite(fpp) && isfinite(fp) && isfinite(fx) && fp != 0 &&
		    fabs(fp) < fabs(fpp) && fabs(fp) < fabs(fx) && ((fp > 0) == (fx > 0)) && ((fp > 0) == (fpp > 0))) {
			NumResult rn;
			if (nd_newton(f, ud, xp, tol, maxit, &rn) == E_OK && rn.value >= xpp && rn.value <= x)
				add_root(rn.value, roots, &found, maxroots, scale);
		}
		xpp = xp; fpp = fp;
		xp = x; fp = fx;
	}
	if (found >= maxroots) *flags |= NR_MAXITER;
	return found;
}
