#include "math/rational.h"
#include <math.h>
#include <limits.h>

bool i64_mul(int64_t a, int64_t b, int64_t *out)
{
	return !__builtin_mul_overflow(a, b, out);
}

bool i64_add(int64_t a, int64_t b, int64_t *out)
{
	return !__builtin_add_overflow(a, b, out);
}

bool i64_pow(int64_t a, int64_t n, int64_t *out)
{
	int64_t r = 1, b = a;
	if (n < 0) return false;
	while (n) {
		if (n & 1) { if (!i64_mul(r, b, &r)) return false; }
		n >>= 1;
		if (n && !i64_mul(b, b, &b)) return false;
	}
	*out = r;
	return true;
}

int64_t rat_gcd(int64_t a, int64_t b)
{
	// trabaja con valores no positivos para evitar el desbordamiento de -INT64_MIN
	if (a > 0) a = -a;
	if (b > 0) b = -b;
	while (b) { int64_t t = a % b; a = b; b = t; }
	return a == INT64_MIN ? INT64_MIN : -a;
}

bool rat_make(int64_t p, int64_t q, Rat *out)
{
	if (q == 0) return false;
	int64_t g = rat_gcd(p, q);
	if (g == INT64_MIN) return false;
	if (g > 1) { p /= g; q /= g; }
	if (q < 0) {
		if (p == INT64_MIN || q == INT64_MIN) return false;
		p = -p; q = -q;
	}
	out->p = p; out->q = q;
	return true;
}

bool rat_add(Rat a, Rat b, Rat *out)
{
	int64_t g = rat_gcd(a.q, b.q);
	int64_t aq = a.q / g, bq = b.q / g;
	int64_t x, y, n, d;
	if (!i64_mul(a.p, bq, &x) || !i64_mul(b.p, aq, &y) || !i64_add(x, y, &n)) return false;
	if (!i64_mul(a.q, bq, &d)) return false;
	return rat_make(n, d, out);
}

bool rat_sub(Rat a, Rat b, Rat *out)
{
	if (b.p == INT64_MIN) return false;
	b.p = -b.p;
	return rat_add(a, b, out);
}

bool rat_mul(Rat a, Rat b, Rat *out)
{
	// simplificación cruzada antes de multiplicar para evitar desbordamientos
	int64_t g1 = rat_gcd(a.p, b.q), g2 = rat_gcd(b.p, a.q);
	if (g1 == 0) g1 = 1;
	if (g2 == 0) g2 = 1;
	int64_t n, d;
	if (!i64_mul(a.p / g1, b.p / g2, &n)) return false;
	if (!i64_mul(a.q / g2, b.q / g1, &d)) return false;
	return rat_make(n, d, out);
}

bool rat_div(Rat a, Rat b, Rat *out)
{
	if (b.p == 0) return false;
	Rat inv;
	if (!rat_make(b.q, b.p, &inv)) return false;
	return rat_mul(a, inv, out);
}

bool rat_pow(Rat a, int64_t n, Rat *out)
{
	if (n < 0) {
		if (a.p == 0 || n == INT64_MIN) return false;
		if (!rat_make(a.q, a.p, &a)) return false;
		n = -n;
	}
	int64_t p, q;
	if (!i64_pow(a.p, n, &p) || !i64_pow(a.q, n, &q)) return false;
	return rat_make(p, q, out);
}

static int64_t floordiv(int64_t a, int64_t b) // b > 0
{
	int64_t q = a / b;
	if ((a % b) != 0 && a < 0) q--;
	return q;
}

int rat_cmp(Rat a, Rat b)
{
	// Comparación exacta por fracciones continuas (sin enteros de 128 bits,
	// que no existen en ARM de 32 bits). Ambos denominadores son > 0.
	int64_t ap = a.p, aq = a.q, bp = b.p, bq = b.q;
	int sign = 1;
	for (int it = 0; it < 200; it++) {
		int64_t ia = floordiv(ap, aq), ib = floordiv(bp, bq);
		if (ia != ib) return (ia < ib ? -1 : 1) * sign;
		int64_t ra, rb, t;
		if (!i64_mul(ia, aq, &t)) break;
		ra = ap - t;
		if (!i64_mul(ib, bq, &t)) break;
		rb = bp - t;
		if (ra == 0 && rb == 0) return 0;
		if (ra == 0) return -sign;
		if (rb == 0) return sign;
		// a = ia + ra/aq, b = ib + rb/bq: comparar aq/ra con bq/rb, invertido
		int64_t np = aq, nq = ra;
		ap = np; aq = nq;
		np = bq; nq = rb;
		bp = np; bq = nq;
		sign = -sign;
	}
	double x = rat_to_double(a), y = rat_to_double(b);
	return x < y ? -1 : (x > y ? 1 : 0);
}

double rat_to_double(Rat a)
{
	return (double)a.p / (double)a.q;
}

bool rat_is_int(Rat a)
{
	return a.q == 1;
}

bool i64_iroot(int64_t n, int k, int64_t *r)
{
	if (k <= 0) return false;
	if (k == 1) { *r = n; return true; }
	bool neg = n < 0;
	if (neg && (k % 2 == 0)) return false;
	if (n == INT64_MIN) return false;
	int64_t m = neg ? -n : n;
	int64_t g = (int64_t)llround(pow((double)m, 1.0 / k));
	for (int64_t c = g - 1; c <= g + 1; c++) {
		if (c < 0) continue;
		int64_t p;
		if (i64_pow(c, k, &p) && p == m) {
			*r = neg ? -c : c;
			return true;
		}
	}
	return false;
}

bool i64_sqfree(int64_t n, int64_t *c, int64_t *s)
{
	if (n <= 0) return false;
	// límite: división por tentativa hasta 1e6 (n <= 1e12). Suficiente y acotado.
	if (n > 1000000000000LL) return false;
	int64_t cc = 1, ss = 1;
	for (int64_t p = 2; p * p <= n; p += (p == 2 ? 1 : 2)) {
		int e = 0;
		while (n % p == 0) { n /= p; e++; }
		for (int i = 0; i < e / 2; i++) cc *= p;
		if (e & 1) ss *= p;
	}
	ss *= n; // n restante es 1 o primo
	*c = cc; *s = ss;
	return true;
}

bool rat_from_double(double x, int64_t maxden, double tol, Rat *out)
{
	if (!isfinite(x) || fabs(x) > 9e15) return false;
	double v = x;
	int64_t h0 = 0, h1 = 1, k0 = 1, k1 = 0;
	for (int i = 0; i < 40; i++) {
		double a = floor(v);
		if (fabs(a) > 9e15) return false;
		int64_t ai = (int64_t)a, h2, k2;
		if (!i64_mul(ai, h1, &h2) || !i64_add(h2, h0, &h2)) return false;
		if (!i64_mul(ai, k1, &k2) || !i64_add(k2, k0, &k2)) return false;
		if (k2 > maxden) break;
		h0 = h1; h1 = h2; k0 = k1; k1 = k2;
		if (fabs((double)h1 / (double)k1 - x) <= tol * fmax(1.0, fabs(x))) break;
		double f = v - a;
		if (f < 1e-15) break;
		v = 1.0 / f;
	}
	if (k1 == 0) return false;
	if (fabs((double)h1 / (double)k1 - x) > tol * fmax(1.0, fabs(x))) return false;
	return rat_make(h1, k1, out);
}
