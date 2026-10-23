#include "math/eigen.h"
#include "math/matrix.h"
#include "math/rational.h"
#include "core/format.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

Cx root_value(const Num *re, const Num *re2, const Num *im, bool complex)
{
	double r = num_to_double(re) + num_to_double(re2);
	if (re->kind == NUM_COMPLEX) return num_to_cx(re);
	return cx(r, complex ? num_to_double(im) : 0.0);
}

// ------------------------------------------------------------------ polinomios (Num)

// valor de p en x (Horner)
static G3Err horner(const Num *c, int deg, const Num *x, Num *out)
{
	Num acc = c[deg];
	for (int k = deg - 1; k >= 0; k--) {
		Num t;
		G3Err e = num_mul(&acc, x, &t);
		if (e) return e;
		if ((e = num_add(&t, &c[k], &acc))) return e;
	}
	*out = acc;
	return E_OK;
}

// divide p por (x - r): q tiene grado deg-1 (división sintética)
static G3Err deflate(Num *c, int deg, const Num *r)
{
	Num carry = c[deg];
	Num q[EIG_MAX + 1];
	for (int k = deg - 1; k >= 0; k--) {
		q[k] = carry;
		Num t;
		G3Err e = num_mul(&carry, r, &t);
		if (e) return e;
		if ((e = num_add(&t, &c[k], &carry))) return e;
	}
	for (int k = 0; k < deg; k++) c[k] = q[k];
	return E_OK;
}

static bool all_rational(const Num *c, int deg)
{
	for (int k = 0; k <= deg; k++) if (!num_is_rational(&c[k])) return false;
	return true;
}

static double poly_residual(const Num *c0, int deg0, Cx z)
{
	Cx acc = cx(0, 0);
	double scale = 0, az = cx_abs(z), pw = 1;
	for (int k = deg0; k >= 0; k--) acc = cx_add(cx_mul(acc, z), num_to_cx(&c0[k]));
	for (int k = 0; k <= deg0; k++) { scale += cx_abs(num_to_cx(&c0[k])) * pw; pw *= az; }
	return cx_abs(acc) / (scale > 0 ? scale : 1);
}

typedef struct { int n; int64_t d[512]; } Divs;

static bool divisors(int64_t v, Divs *out)
{
	out->n = 0;
	if (v < 0) v = -v;
	if (v == 0 || v > 1000000000000LL) return false;
	for (int64_t i = 1; i * i <= v; i++) {
		if (v % i) continue;
		if (out->n + 2 > 512) return false;
		out->d[out->n++] = i;
		if (i != v / i) out->d[out->n++] = v / i;
	}
	return true;
}

static void add_root(PolyRoots *o, Num re, Num re2, Num im, bool complex, bool exact)
{
	// misma raíz exacta ya presente -> multiplicidad
	for (int i = 0; i < o->count; i++) {
		if (o->r[i].complex != complex || !exact || !o->r[i].exact) continue;
		if (num_cmp(&o->r[i].re, &re) == 0 && num_cmp(&o->r[i].re2, &re2) == 0 &&
		    (!complex || num_cmp(&o->r[i].im, &im) == 0)) { o->r[i].mult++; return; }
	}
	if (o->count >= EIG_MAX) return;
	o->r[o->count].re = re;
	o->r[o->count].re2 = re2;
	o->r[o->count].im = im;
	o->r[o->count].complex = complex;
	o->r[o->count].exact = exact;
	o->r[o->count].mult = 1;
	o->count++;
}

// Aberth para un polinomio de coeficientes complejos (double)
static int aberth(const Cx *c, int deg, Cx *z)
{
	double R = 0;
	for (int k = 0; k < deg; k++) { double t = cx_abs(c[k]) / cx_abs(c[deg]); if (t > R) R = t; }
	R = 1 + R;
	for (int i = 0; i < deg; i++) z[i] = cx_polar(R * (0.5 + 0.5 * i / deg), 2 * 3.14159265358979 * i / deg + 0.4);
	for (int it = 0; it < 500; it++) {
		double maxoff = 0;
		for (int i = 0; i < deg; i++) {
			Cx p = c[deg], dp = cx(0, 0);
			for (int k = deg - 1; k >= 0; k--) { dp = cx_add(cx_mul(dp, z[i]), p); p = cx_add(cx_mul(p, z[i]), c[k]); }
			Cx ratio;
			if (!cx_div(p, dp, &ratio)) ratio = cx(1e-8, 1e-8);
			Cx sum = cx(0, 0);
			for (int j = 0; j < deg; j++) {
				if (j == i) continue;
				Cx t;
				if (cx_div(cx(1, 0), cx_sub(z[i], z[j]), &t)) sum = cx_add(sum, t);
			}
			Cx den = cx_sub(cx(1, 0), cx_mul(ratio, sum)), off;
			if (!cx_div(ratio, den, &off)) off = ratio;
			z[i] = cx_sub(z[i], off);
			double o = cx_abs(off) / fmax(1.0, cx_abs(z[i]));
			if (o > maxoff) maxoff = o;
		}
		if (maxoff < 1e-15) return it;
	}
	return -1;
}

G3Err poly_roots_num(const Num *coef, int deg, const G3Settings *s, PolyRoots *o)
{
	memset(o, 0, sizeof *o);
	Num c[EIG_MAX + 1];
	while (deg > 0 && num_is_zero(&coef[deg])) deg--;     // coeficiente principal nulo
	if (deg < 1) return E_DOMAIN;
	if (deg > EIG_MAX) return E_LIMIT;
	for (int k = 0; k <= deg; k++) c[k] = coef[k];
	int d = deg;
	G3Err e;
	char meth[96] = "";
	// raíces nulas
	while (d > 0 && num_is_zero(&c[0])) {
		add_root(o, num_int(0), num_int(0), num_int(0), false, true);
		for (int k = 0; k < d; k++) c[k] = c[k + 1];
		d--;
	}
	// raíces racionales (exactas)
	if (d >= 3 && all_rational(c, d)) {
		int64_t L = 1;
		bool ok = true;
		for (int k = 0; k <= d && ok; k++) {
			int64_t g = rat_gcd(L, c[k].q);
			if (!i64_mul(L / g, c[k].q, &L) || L > 1000000000LL) ok = false;
		}
		int64_t a0 = 0, an = 0;
		if (ok) {
			Num Ln = num_int(L), t;
			ok = !num_mul(&c[0], &Ln, &t) && num_is_int(&t, &a0) && !num_mul(&c[d], &Ln, &t) && num_is_int(&t, &an);
		}
		static Divs dp, dq;
		if (ok && divisors(a0, &dp) && divisors(an, &dq) && (long)dp.n * dq.n <= 4000) {
			for (int i = 0; i < dp.n && d >= 3; i++)
				for (int j = 0; j < dq.n && d >= 3; j++)
					for (int sg = -1; sg <= 1 && d >= 3; sg += 2) {
						Num r = num_rat(sg * dp.d[i], dq.d[j]), v;
						while (d >= 1 && !horner(c, d, &r, &v) && num_is_zero(&v) && v.kind == NUM_EXACT) {
							add_root(o, r, num_int(0), num_int(0), false, true);
							if ((e = deflate(c, d, &r))) return e;
							d--;
						}
					}
			snprintf(meth, sizeof meth, "ra\xC3\xAD" "ces racionales exactas");
		}
	}
	// grado 1 y 2 restantes: exactos (o aproximados si los coeficientes lo son)
	if (d == 1) {
		Num r, nc0;
		if ((e = num_neg(&c[0], &nc0)) || (e = num_div(&nc0, &c[1], &r))) return e;
		if (r.kind == NUM_COMPLEX) { add_root(o, num_real(r.re), num_int(0), num_real(r.im), true, false); o->any_numeric = true; }
		else add_root(o, r, num_int(0), num_int(0), false, r.kind == NUM_EXACT);
		d = 0;
	} else if (d == 2) {
		Num a = c[2], b = c[1], cc = c[0], b2, ac, ac4, D, two = num_int(2), four = num_int(4), a2, nb, base;
		if ((e = num_mul(&b, &b, &b2)) || (e = num_mul(&a, &cc, &ac)) || (e = num_mul(&four, &ac, &ac4)) ||
		    (e = num_sub(&b2, &ac4, &D)) || (e = num_mul(&two, &a, &a2)) || (e = num_neg(&b, &nb)) ||
		    (e = num_div(&nb, &a2, &base)))
			return e;
		bool real_coefs = a.kind != NUM_COMPLEX && b.kind != NUM_COMPLEX && cc.kind != NUM_COMPLEX;
		if (real_coefs) {
			bool exact = base.kind == NUM_EXACT && D.kind == NUM_EXACT;
			int sg = num_sign(&D);
			if (sg == 0) {
				add_root(o, base, num_int(0), num_int(0), false, exact);
				add_root(o, base, num_int(0), num_int(0), false, exact);
			} else {
				Num ad = D, sq, off;
				if (sg < 0) num_neg(&D, &ad);
				G3Settings rs = *s;
				rs.complex_mode = false;
				if ((e = num_func1(BI_SQRT, &ad, &rs, &sq)) || (e = num_div(&sq, &a2, &off))) return e;
				if (num_sign(&off) < 0) num_neg(&off, &off);
				exact = exact && off.kind == NUM_EXACT;
				Num moff;
				num_neg(&off, &moff);
				if (sg > 0) {
					// base ± off (si off es racional se suman en un único número)
					Num r1, r2;
					if (num_is_rational(&off) && num_is_rational(&base)) {
						num_add(&base, &moff, &r1);
						num_add(&base, &off, &r2);
						add_root(o, r1, num_int(0), num_int(0), false, exact);
						add_root(o, r2, num_int(0), num_int(0), false, exact);
					} else {
						add_root(o, base, moff, num_int(0), false, exact);
						add_root(o, base, off, num_int(0), false, exact);
					}
				} else {
					add_root(o, base, num_int(0), moff, true, exact);
					add_root(o, base, num_int(0), off, true, exact);
				}
			}
		} else {
			// coeficientes complejos: fórmula cuadrática en complejos (aproximada)
			Cx A = num_to_cx(&a), B = num_to_cx(&b), Dc = num_to_cx(&D);
			Cx sq = cx_sqrt(Dc), r1, r2;
			cx_div(cx_sub(cx(-B.re, -B.im), sq), cx_mul(cx(2, 0), A), &r1);
			cx_div(cx_add(cx(-B.re, -B.im), sq), cx_mul(cx(2, 0), A), &r2);
			add_root(o, num_real(r1.re), num_int(0), num_real(r1.im), r1.im != 0, false);
			add_root(o, num_real(r2.re), num_int(0), num_real(r2.im), r2.im != 0, false);
			o->any_numeric = true;
		}
		if (!meth[0]) snprintf(meth, sizeof meth, "f\xC3\xB3rmula cuadr\xC3\xA1tica");
		d = 0;
	}
	// grado >= 3 restante: Aberth (numérico)
	if (d >= 3) {
		Cx cc[EIG_MAX + 1], z[EIG_MAX];
		for (int k = 0; k <= d; k++) cc[k] = num_to_cx(&c[k]);
		if (aberth(cc, d, z) < 0) {
			snprintf(o->method, sizeof o->method, "Aberth sin convergencia");
			return E_NOCONV;
		}
		bool used[EIG_MAX] = {false};
		for (int i = 0; i < d; i++) {
			if (used[i]) continue;
			// agrupa raíces casi iguales (raíces múltiples convergen peor: tolerancia amplia)
			Cx sum = z[i];
			int m = 1;
			for (int j = i + 1; j < d; j++)
				if (!used[j] && cx_abs(cx_sub(z[i], z[j])) < 1e-5 * fmax(1.0, cx_abs(z[i]))) { used[j] = true; sum = cx_add(sum, z[j]); m++; }
			Cx r = cx(sum.re / m, sum.im / m);
			if (fabs(r.im) < 1e-9 * fmax(1.0, fabs(r.re))) r.im = 0;
			// una entrada por raíz distinta, con su multiplicidad
			int before = o->count;
			add_root(o, num_real(r.re), num_int(0), num_real(r.im), r.im != 0, false);
			if (o->count > before) o->r[o->count - 1].mult = m;
		}
		o->any_numeric = true;
		snprintf(meth + strlen(meth), sizeof meth - strlen(meth), "%sAberth (num\xC3\xA9rico)", meth[0] ? " + " : "");
	}
	snprintf(o->method, sizeof o->method, "%s", meth[0] ? meth : "directo");
	for (int i = 0; i < o->count; i++)
		o->r[i].residual = poly_residual(coef, deg, root_value(&o->r[i].re, &o->r[i].re2, &o->r[i].im, o->r[i].complex));
	return E_OK;
}

// ------------------------------------------------------------------ valores propios

// p(λ) = det(λI - A) por Faddeev-LeVerrier: M_1 = I, c_{n-1} = -tr(A);
// M_k = A M_{k-1} + c_{n-k+1} I, c_{n-k} = -tr(A M_k) / k
static G3Err charpoly_fl(Arena *a, const Matrix *A, Num *c)
{
	int n = A->rows;
	Matrix *M, *AM, *I;
	G3Err e;
	if ((e = mat_identity(a, n, &I))) return e;
	c[n] = num_int(1);
	M = mat_new(a, n, n);              // M_0 = 0
	if (!M) return E_MEMORY;
	for (int k = 1; k <= n; k++) {
		// M_k = A M_{k-1} + c_{n-k+1} I
		if ((e = mat_mul(a, A, M, &AM))) return e;
		Matrix *cI;
		if ((e = mat_scale(a, I, &c[n - k + 1], false, &cI))) return e;
		if ((e = mat_add(a, AM, cI, false, &M))) return e;
		Matrix *AMk;
		if ((e = mat_mul(a, A, M, &AMk))) return e;
		Num tr, kk = num_int(k), q;
		if ((e = mat_trace(AMk, &tr))) return e;
		if ((e = num_div(&tr, &kk, &q))) return e;
		if ((e = num_neg(&q, &c[n - k]))) return e;
	}
	return E_OK;
}

// vector entero primitivo con el primer elemento no nulo positivo (si es exacto)
static void tidy_vector(Num *v, int n)
{
	bool rat = true;
	for (int i = 0; i < n; i++) if (!num_is_rational(&v[i])) rat = false;
	if (rat) {
		int64_t L = 1, G = 0;
		for (int i = 0; i < n; i++) { int64_t g = rat_gcd(L, v[i].q); if (!i64_mul(L / g, v[i].q, &L)) return; }
		Num Ln = num_int(L);
		for (int i = 0; i < n; i++) num_mul(&v[i], &Ln, &v[i]);
		for (int i = 0; i < n; i++) G = rat_gcd(G, v[i].p);
		if (G > 1) { Num Gn = num_int(G); for (int i = 0; i < n; i++) num_div(&v[i], &Gn, &v[i]); }
	}
	for (int i = 0; i < n; i++) {
		int sg = num_sign(&v[i]);
		if (sg == 0) continue;
		if (sg < 0) for (int j = 0; j < n; j++) num_neg(&v[j], &v[j]);
		break;
	}
}

static double residual(const Matrix *A, const Num *v, double lam)
{
	int n = A->rows;
	double num = 0, den = 0;
	for (int i = 0; i < n; i++) {
		double s = 0;
		for (int j = 0; j < n; j++) s += num_to_double(mat_cat(A, i, j)) * num_to_double(&v[j]);
		double r = s - lam * num_to_double(&v[i]);
		num += r * r;
		den += num_to_double(&v[i]) * num_to_double(&v[i]);
	}
	return den > 0 ? sqrt(num / den) : INFINITY;
}

// resolución densa en double con pivoteo parcial; false si es singular
static bool solve_d(double *M, double *b, int n)
{
	for (int col = 0; col < n; col++) {
		int p = col;
		for (int r = col + 1; r < n; r++) if (fabs(M[r * n + col]) > fabs(M[p * n + col])) p = r;
		if (fabs(M[p * n + col]) < 1e-300) return false;
		if (p != col) {
			for (int k = 0; k < n; k++) { double t = M[col * n + k]; M[col * n + k] = M[p * n + k]; M[p * n + k] = t; }
			double t = b[col]; b[col] = b[p]; b[p] = t;
		}
		for (int r = col + 1; r < n; r++) {
			double f = M[r * n + col] / M[col * n + col];
			for (int k = col; k < n; k++) M[r * n + k] -= f * M[col * n + k];
			b[r] -= f * b[col];
		}
	}
	for (int r = n - 1; r >= 0; r--) {
		double s = b[r];
		for (int k = r + 1; k < n; k++) s -= M[r * n + k] * b[k];
		b[r] = s / M[r * n + r];
	}
	return true;
}

static void inverse_iteration(const Matrix *A, double lam, Num *out)
{
	int n = A->rows;
	double M[EIG_MAX * EIG_MAX], x[EIG_MAX];
	for (int i = 0; i < n; i++) x[i] = 1.0 + 0.1 * i;
	double mu = lam + 1e-10 * fmax(1.0, fabs(lam));
	for (int it = 0; it < 6; it++) {
		for (int i = 0; i < n; i++)
			for (int j = 0; j < n; j++) M[i * n + j] = num_to_double(mat_cat(A, i, j)) - (i == j ? mu : 0);
		if (!solve_d(M, x, n)) { mu += 1e-8 * fmax(1.0, fabs(lam)); continue; }
		double nn = 0;
		for (int i = 0; i < n; i++) nn += x[i] * x[i];
		nn = sqrt(nn);
		if (!(nn > 0) || !isfinite(nn)) break;
		for (int i = 0; i < n; i++) x[i] /= nn;
	}
	// signo: primera componente significativa positiva
	for (int i = 0; i < n; i++) {
		if (fabs(x[i]) < 1e-12) continue;
		if (x[i] < 0) for (int j = 0; j < n; j++) x[j] = -x[j];
		break;
	}
	for (int i = 0; i < n; i++) out[i] = num_real(fabs(x[i]) < 1e-14 ? 0.0 : x[i]);
}

G3Err eigen_compute(Arena *a, const G3Settings *s, const Matrix *A, EigenResult *out, char *msg, size_t msgn)
{
	memset(out, 0, sizeof *out);
	if (msg && msgn) msg[0] = 0;
	if (A->rows != A->cols) { if (msg) snprintf(msg, msgn, "La matriz debe ser cuadrada"); return E_DIM; }
	for (int i = 0; i < A->rows * A->cols; i++)
		if (A->e[i].kind == NUM_COMPLEX) { if (msg) snprintf(msg, msgn, "Matrices complejas no admitidas"); return E_TYPE; }
	int n = A->rows;
	out->n = n;
	size_t mk = arena_mark(a);
	G3Err e = charpoly_fl(a, A, out->poly);
	arena_release(a, mk);
	if (e) { if (msg) snprintf(msg, msgn, "Polinomio caracter\xC3\xADstico: %s", g3_err_name(e)); return e; }
	out->poly_exact = true;
	for (int k = 0; k <= n; k++) if (out->poly[k].kind != NUM_EXACT) out->poly_exact = false;
	PolyRoots pr;
	e = poly_roots_num(out->poly, n, s, &pr);
	if (e) { if (msg) snprintf(msg, msgn, "Ra\xC3\xAD" "ces: %s", pr.method[0] ? pr.method : g3_err_name(e)); return e; }
	out->any_numeric = pr.any_numeric;
	out->count = pr.count;
	bool cplx_note = false;
	for (int i = 0; i < pr.count; i++) {
		EigVal *v = &out->v[i];
		v->re = pr.r[i].re;
		v->re2 = pr.r[i].re2;
		v->im = pr.r[i].im;
		v->complex = pr.r[i].complex;
		v->exact = pr.r[i].exact;
		v->mult = pr.r[i].mult;
		if (v->complex) { cplx_note = true; continue; }
		double lam = num_to_double(&v->re) + num_to_double(&v->re2);
		bool rational = v->exact && num_is_rational(&v->re) && num_is_zero(&v->re2);
		if (rational) {
			// núcleo exacto de A - λI
			size_t m2 = arena_mark(a);
			Matrix *B = mat_clone(a, A), *R;
			int rank;
			if (!B) return E_MEMORY;
			for (int k = 0; k < n; k++) num_sub(mat_at(B, k, k), &v->re, mat_at(B, k, k));
			if (!mat_rref(a, B, &R, &rank)) {
				int pivcol[EIG_MAX], np = 0;
				bool is_piv[EIG_MAX] = {false};
				for (int r = 0, col = 0; r < rank && col < n; col++)
					if (!num_is_zero(mat_at(R, r, col))) { pivcol[np++] = col; is_piv[col] = true; r++; }
				for (int f = 0; f < n && v->nvec < EIG_MAX; f++) {
					if (is_piv[f]) continue;
					Num *vec = v->vec[v->nvec];
					for (int k = 0; k < n; k++) vec[k] = num_int(0);
					vec[f] = num_int(1);
					for (int r = 0; r < np; r++) num_neg(mat_at(R, r, f), &vec[pivcol[r]]);
					tidy_vector(vec, n);
					v->nvec++;
				}
			}
			arena_release(a, m2);
		}
		if (v->nvec == 0) {   // aproximado o sin núcleo exacto: iteración inversa
			inverse_iteration(A, lam, v->vec[0]);
			v->nvec = 1;
		}
		double worst = 0;
		for (int k = 0; k < v->nvec; k++) { double r = residual(A, v->vec[k], lam); if (r > worst) worst = r; }
		v->residual = worst;
	}
	snprintf(out->note, sizeof out->note, "%.40s%s", pr.method,
	         cplx_note ? "; vectores de valores complejos no calculados (matrices complejas no admitidas)" : "");
	return E_OK;
}

void fmt_root(const Num *re, const Num *re2, const Num *im, bool complex, const G3Settings *s,
              bool pretty, char *buf, size_t n)
{
	char a[64], b[64];
	fmt_num(re, s, pretty, true, a, sizeof a);
	if (complex) {
		Num ai = *im;
		bool neg = num_sign(&ai) < 0;
		if (neg) num_neg(&ai, &ai);
		fmt_num(&ai, s, pretty, true, b, sizeof b);
		const char *bi = strcmp(b, "1") ? b : "";
		if (num_is_zero(re)) snprintf(buf, n, "%s%si", neg ? "-" : "", bi);
		else snprintf(buf, n, "%s%s%si", a, neg ? "-" : "+", bi);
		return;
	}
	if (num_is_zero(re2)) { snprintf(buf, n, "%s", a); return; }
	Num r2 = *re2;
	bool neg = num_sign(&r2) < 0;
	if (neg) num_neg(&r2, &r2);
	fmt_num(&r2, s, pretty, true, b, sizeof b);
	if (num_is_zero(re)) snprintf(buf, n, "%s%s", neg ? "-" : "", b);
	else snprintf(buf, n, "%s%s%s", a, neg ? "-" : "+", b);
}
