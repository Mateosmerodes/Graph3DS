#include "core/num.h"
#include "math/rational.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

// ---------------------------------------------------------------- constructores

static Num make_exact_raw(int64_t p, int64_t q, int64_t rad, int pik)
{
	Num n;
	memset(&n, 0, sizeof n);
	n.kind = NUM_EXACT;
	n.p = p; n.q = q; n.rad = rad; n.pik = (int8_t)pik;
	if (p == 0) { n.rad = 1; n.pik = 0; n.q = 1; }
	return n;
}

Num num_int(int64_t v) { return make_exact_raw(v, 1, 1, 0); }

Num num_rat(int64_t p, int64_t q)
{
	Rat r;
	if (!rat_make(p, q, &r)) return num_real((double)p / (double)q);
	return make_exact_raw(r.p, r.q, 1, 0);
}

Num num_real(double v)
{
	Num n;
	memset(&n, 0, sizeof n);
	n.kind = NUM_REAL;
	n.re = v;
	n.q = 1; n.rad = 1;
	return n;
}

Num num_complex(double re, double im)
{
	if (im == 0) return num_real(re);
	Num n = num_real(re);
	n.kind = NUM_COMPLEX;
	n.im = im;
	return n;
}

Num num_pi(void) { return make_exact_raw(1, 1, 1, 1); }

static Num from_cx(Cx z) { return num_complex(z.re, z.im); }

// ---------------------------------------------------------------- consultas

bool num_is_zero(const Num *a)
{
	switch (a->kind) {
	case NUM_EXACT: return a->p == 0;
	case NUM_REAL: return a->re == 0;
	default: return a->re == 0 && a->im == 0;
	}
}

bool num_is_exact(const Num *a) { return a->kind == NUM_EXACT; }
bool num_is_rational(const Num *a) { return a->kind == NUM_EXACT && a->rad == 1 && a->pik == 0; }

bool num_is_int(const Num *a, int64_t *out)
{
	if (!num_is_rational(a) || a->q != 1) return false;
	if (out) *out = a->p;
	return true;
}

bool num_is_real(const Num *a) { return a->kind != NUM_COMPLEX; }

double num_to_double(const Num *a)
{
	if (a->kind != NUM_EXACT) return a->re;
	double v = (double)a->p / (double)a->q;
	if (a->rad != 1) v *= sqrt((double)a->rad);
	if (a->pik) v *= pow(M_PI, a->pik);
	return v;
}

Cx num_to_cx(const Num *a)
{
	if (a->kind == NUM_COMPLEX) return cx(a->re, a->im);
	return cx(num_to_double(a), 0);
}

int num_sign(const Num *a)
{
	if (a->kind == NUM_EXACT) return a->p > 0 ? 1 : (a->p < 0 ? -1 : 0);
	return a->re > 0 ? 1 : (a->re < 0 ? -1 : 0);
}

Num num_approx(const Num *a)
{
	if (a->kind == NUM_EXACT) return num_real(num_to_double(a));
	return *a;
}

// Comprueba la finitud de un resultado aproximado
static G3Err fin_real(double v, Num *out)
{
	if (isnan(v)) return E_DOMAIN;
	if (isinf(v)) return E_OVERFLOW;
	*out = num_real(v);
	return E_OK;
}

static G3Err fin_cx(Cx z, Num *out)
{
	if (isnan(z.re) || isnan(z.im)) return E_DOMAIN;
	if (isinf(z.re) || isinf(z.im)) return E_OVERFLOW;
	*out = from_cx(z);
	return E_OK;
}

// construye q·√rad·π^k comprobando límites; false si no es representable
static bool exact_build(Rat c, int64_t rad, int pik, Num *out)
{
	if (pik > G3_PI_POW_MAX || pik < -G3_PI_POW_MAX) return false;
	if (rad < 1) return false;
	*out = make_exact_raw(c.p, c.q, rad, pik);
	return true;
}

static Rat coef(const Num *a) { Rat r = {a->p, a->q}; return r; }

// ---------------------------------------------------------------- aritmética

G3Err num_neg(const Num *a, Num *out)
{
	if (a->kind == NUM_EXACT && a->p != INT64_MIN) {
		*out = *a;
		out->p = -a->p;
		return E_OK;
	}
	if (a->kind == NUM_COMPLEX) { *out = num_complex(-a->re, -a->im); return E_OK; }
	return fin_real(-num_to_double(a), out);
}

G3Err num_add(const Num *a, const Num *b, Num *out)
{
	if (a->kind == NUM_EXACT && b->kind == NUM_EXACT) {
		if (a->p == 0) { *out = *b; return E_OK; }
		if (b->p == 0) { *out = *a; return E_OK; }
		if (a->rad == b->rad && a->pik == b->pik) {
			Rat r;
			if (rat_add(coef(a), coef(b), &r) && exact_build(r, a->rad, a->pik, out)) return E_OK;
		}
	}
	if (a->kind == NUM_COMPLEX || b->kind == NUM_COMPLEX)
		return fin_cx(cx_add(num_to_cx(a), num_to_cx(b)), out);
	return fin_real(num_to_double(a) + num_to_double(b), out);
}

G3Err num_sub(const Num *a, const Num *b, Num *out)
{
	Num nb;
	G3Err e = num_neg(b, &nb);
	if (e) return e;
	return num_add(a, &nb, out);
}

static bool exact_mul(const Num *a, const Num *b, Num *out)
{
	Rat c;
	if (!rat_mul(coef(a), coef(b), &c)) return false;
	int64_t s = a->rad, t = b->rad, rad = 1;
	if (s != 1 || t != 1) {
		int64_t g = rat_gcd(s, t);
		Rat gr = {g, 1};
		if (!rat_mul(c, gr, &c)) return false;       // √s·√t = g·√(s' t')
		if (!i64_mul(s / g, t / g, &rad)) return false;
	}
	return exact_build(c, rad, a->pik + b->pik, out);
}

G3Err num_mul(const Num *a, const Num *b, Num *out)
{
	if (a->kind == NUM_EXACT && b->kind == NUM_EXACT && exact_mul(a, b, out)) return E_OK;
	if (a->kind == NUM_COMPLEX || b->kind == NUM_COMPLEX)
		return fin_cx(cx_mul(num_to_cx(a), num_to_cx(b)), out);
	return fin_real(num_to_double(a) * num_to_double(b), out);
}

static bool exact_div(const Num *a, const Num *b, Num *out)
{
	Rat c;
	if (!rat_div(coef(a), coef(b), &c)) return false;
	int64_t s = a->rad, t = b->rad, rad = 1;
	if (s != 1 || t != 1) {
		// √s/√t = √(s' t') / t'   con s = g s', t = g t'
		int64_t g = rat_gcd(s, t);
		int64_t s1 = s / g, t1 = t / g;
		Rat tr = {t1, 1};
		if (!rat_div(c, tr, &c)) return false;
		if (!i64_mul(s1, t1, &rad)) return false;
	}
	return exact_build(c, rad, a->pik - b->pik, out);
}

G3Err num_div(const Num *a, const Num *b, Num *out)
{
	if (num_is_zero(b)) return E_DIV0;
	if (a->kind == NUM_EXACT && b->kind == NUM_EXACT && exact_div(a, b, out)) return E_OK;
	if (a->kind == NUM_COMPLEX || b->kind == NUM_COMPLEX) {
		Cx z;
		if (!cx_div(num_to_cx(a), num_to_cx(b), &z)) return E_DIV0;
		return fin_cx(z, out);
	}
	return fin_real(num_to_double(a) / num_to_double(b), out);
}

// ---------------------------------------------------------------- potencias

// a^n exacto con n entero
static bool exact_powi(const Num *a, int64_t n, Num *out)
{
	if (n == 0) { *out = num_int(1); return true; }
	if (a->p == 0) {
		if (n < 0) return false;
		*out = num_int(0);
		return true;
	}
	if (n > 4096 || n < -4096) return false;
	Rat c;
	if (!rat_pow(coef(a), n, &c)) return false;
	int64_t rad = 1;
	if (a->rad != 1) {
		// (√s)^n = s^(n div 2) · √s^(n mod 2)
		int64_t m = n < 0 ? -n : n, sp;
		if (!i64_pow(a->rad, m / 2, &sp)) return false;
		Rat f = {sp, 1};
		if (n < 0) {
			if (!rat_div(c, f, &c)) return false;
			if (m & 1) {   // 1/√s = √s / s
				Rat sr = {a->rad, 1};
				if (!rat_div(c, sr, &c)) return false;
				rad = a->rad;
			}
		} else {
			if (!rat_mul(c, f, &c)) return false;
			if (m & 1) rad = a->rad;
		}
	}
	int64_t pk = (int64_t)a->pik * n;
	if (pk > G3_PI_POW_MAX || pk < -G3_PI_POW_MAX) return false;
	return exact_build(c, rad, (int)pk, out);
}

// raíz cuadrada exacta de un racional >= 0
static bool exact_sqrt_rat(Rat r, Num *out)
{
	// √(p/q) = √(p·q) / q
	int64_t n, c, s;
	if (!i64_mul(r.p, r.q, &n)) return false;
	if (n == 0) { *out = num_int(0); return true; }
	if (!i64_sqfree(n, &c, &s)) return false;
	Rat k;
	if (!rat_make(c, r.q, &k)) return false;
	return exact_build(k, s, 0, out);
}

// raíz k-ésima exacta de un racional (si es potencia perfecta)
static bool exact_kroot_rat(Rat r, int64_t k, Num *out)
{
	if (k == 2 && r.p >= 0) return exact_sqrt_rat(r, out);
	if (k > 64) return false;
	int64_t a, b;
	if (!i64_iroot(r.p, (int)k, &a) || !i64_iroot(r.q, (int)k, &b)) return false;
	*out = num_rat(a, b);
	return true;
}

static G3Err real_or_complex_pow(const Num *a, const Num *b, const G3Settings *s, Num *out)
{
	if (a->kind != NUM_COMPLEX && b->kind != NUM_COMPLEX) {
		double x = num_to_double(a), y = num_to_double(b);
		G3Err err = E_OK;
		double r = rf_pow(x, y, &err);
		if (err == E_OK) return fin_real(r, out);
		if (err == E_DOMAIN && s->complex_mode) {
			Cx z;
			cx_pow(cx(x, 0), cx(y, 0), &z);
			return fin_cx(z, out);
		}
		return err;
	}
	Cx z;
	if (!cx_pow(num_to_cx(a), num_to_cx(b), &z)) return E_DIV0;
	return fin_cx(z, out);
}

G3Err num_pow(const Num *a, const Num *b, const G3Settings *s, Num *out)
{
	if (num_is_zero(a) && num_is_zero(b)) return E_DOMAIN;  // 0^0 indefinido
	if (num_is_zero(a) && num_sign(b) < 0 && num_is_real(b)) return E_DIV0;
	int64_t n;
	if (a->kind == NUM_EXACT && num_is_int(b, &n)) {
		if (exact_powi(a, n, out)) return E_OK;
	}
	if (a->kind == NUM_EXACT && num_is_rational(a) && num_is_rational(b) && b->q > 1 && b->q <= 64) {
		// a^(p/q) = (a^(1/q))^p
		Rat ra = coef(a);
		Num root;
		bool ok = false;
		if (ra.p >= 0 || (b->q % 2 == 1)) {
			ok = exact_kroot_rat(ra, b->q, &root);
		}
		if (ok && exact_powi(&root, b->p, out)) return E_OK;
	}
	if (a->kind == NUM_COMPLEX && num_is_int(b, &n) && n >= -64 && n <= 64) {
		Cx z = cx_powi(num_to_cx(a), n < 0 ? -n : n);
		if (n < 0) {
			if (!cx_div(cx(1, 0), z, &z)) return E_DIV0;
		}
		return fin_cx(z, out);
	}
	return real_or_complex_pow(a, b, s, out);
}

G3Err num_fact(const Num *a, Num *out)
{
	int64_t n;
	if (num_is_int(a, &n)) {
		if (n < 0) return E_DOMAIN;
		if (n <= 20) {
			int64_t r = 1;
			for (int64_t i = 2; i <= n; i++) r *= i;
			*out = num_int(r);
			return E_OK;
		}
	}
	if (a->kind == NUM_COMPLEX) return E_DOMAIN;
	G3Err err = E_OK;
	double v = rf_fact(num_to_double(a), &err);
	if (err) return err;
	return fin_real(v, out);
}

G3Err num_degree(const Num *a, const G3Settings *s, Num *out)
{
	if (s->angle == ANG_DEG) { *out = *a; return E_OK; }
	Num f = make_exact_raw(1, 180, 1, 1);   // π/180
	return num_mul(a, &f, out);
}

// ---------------------------------------------------------------- trigonometría exacta

// sin(k·π/12) para k = 0..12, como (p, q, rad); solo k múltiplo de 2 o 3
typedef struct { int8_t ok; int8_t p, q, rad; } TrigVal;
static const TrigVal sin_tab[13] = {
	{1, 0, 1, 1},  // 0
	{0, 0, 0, 0},  // 15°
	{1, 1, 2, 1},  // 30°  1/2
	{1, 1, 2, 2},  // 45°  √2/2
	{1, 1, 2, 3},  // 60°  √3/2
	{0, 0, 0, 0},  // 75°
	{1, 1, 1, 1},  // 90°  1
	{0, 0, 0, 0},
	{1, 1, 2, 3},  // 120°
	{1, 1, 2, 2},  // 135°
	{1, 1, 2, 1},  // 150°
	{0, 0, 0, 0},
	{1, 0, 1, 1},  // 180°
};

// Si el ángulo es un múltiplo exacto de π/12 (π/6 o π/4), devuelve k en [0,24)
static bool angle_k12(const Num *a, const G3Settings *s, int *k)
{
	if (a->kind != NUM_EXACT) return false;
	Rat r;   // ángulo / π
	if (a->p == 0) { *k = 0; return true; }
	if (s->angle == ANG_RAD) {
		if (a->rad != 1 || a->pik != 1) return false;
		r = coef(a);
	} else {
		if (a->rad != 1 || a->pik != 0) return false;
		Rat c180 = {180, 1};
		if (!rat_div(coef(a), c180, &r)) return false;
	}
	// r·12 debe ser entero
	Rat r12, twelve = {12, 1};
	if (!rat_mul(r, twelve, &r12) || r12.q != 1) return false;
	int64_t kk = r12.p % 24;
	if (kk < 0) kk += 24;
	*k = (int)kk;
	return true;
}

static bool exact_sin_k(int k, Num *out)
{
	k %= 24;
	int sign = 1;
	if (k >= 12) { k -= 12; sign = -1; }
	const TrigVal *t = &sin_tab[k];
	if (!t->ok) return false;
	*out = make_exact_raw(sign * t->p, t->q, t->rad, 0);
	return true;
}

static bool exact_trig(BuiltinId id, const Num *a, const G3Settings *s, Num *out, G3Err *err)
{
	int k;
	if (!angle_k12(a, s, &k)) return false;
	Num sv, cv;
	if (!exact_sin_k(k, &sv) || !exact_sin_k(k + 6, &cv)) return false;
	switch (id) {
	case BI_SIN: *out = sv; return true;
	case BI_COS: *out = cv; return true;
	case BI_TAN:
		if (num_is_zero(&cv)) { *err = E_DOMAIN; return true; }
		*err = num_div(&sv, &cv, out);
		return true;
	case BI_SEC:
		if (num_is_zero(&cv)) { *err = E_DOMAIN; return true; }
		{ Num one = num_int(1); *err = num_div(&one, &cv, out); }
		return true;
	case BI_CSC:
		if (num_is_zero(&sv)) { *err = E_DOMAIN; return true; }
		{ Num one = num_int(1); *err = num_div(&one, &sv, out); }
		return true;
	case BI_COT:
		if (num_is_zero(&sv)) { *err = E_DOMAIN; return true; }
		*err = num_div(&cv, &sv, out);
		return true;
	default: return false;
	}
}

// ángulo exacto k·π/12 en la unidad activa
static Num angle_from_k12(int k, const G3Settings *s)
{
	if (s->angle == ANG_DEG) return num_int(15 * k);
	Num r = num_rat(k, 12);
	if (r.p != 0) r.pik = 1;
	return r;
}

static bool num_eq_exact(const Num *a, int p, int q, int rad)
{
	return a->kind == NUM_EXACT && a->pik == 0 && a->rad == rad && a->p == p && a->q == q;
}

static bool exact_inverse_trig(BuiltinId id, const Num *a, const G3Settings *s, Num *out)
{
	if (a->kind != NUM_EXACT || a->pik != 0) return false;
	int sign = a->p < 0 ? -1 : 1;
	Num v = *a;
	if (sign < 0) v.p = -v.p;
	int k = -1;   // ángulo de |a| en unidades de π/12
	if (id == BI_ASIN || id == BI_ACOS) {
		if (num_eq_exact(&v, 0, 1, 1) || v.p == 0) k = 0;
		else if (num_eq_exact(&v, 1, 2, 1)) k = 2;
		else if (num_eq_exact(&v, 1, 2, 2)) k = 3;
		else if (num_eq_exact(&v, 1, 2, 3)) k = 4;
		else if (num_eq_exact(&v, 1, 1, 1)) k = 6;
		if (k < 0) return false;
		int ks = sign * k;            // asin
		if (id == BI_ACOS) ks = 6 - ks;
		*out = angle_from_k12(ks, s);
		return true;
	}
	if (id == BI_ATAN) {
		if (v.p == 0) k = 0;
		else if (num_eq_exact(&v, 1, 3, 3)) k = 2;
		else if (num_eq_exact(&v, 1, 1, 1)) k = 3;
		else if (num_eq_exact(&v, 1, 1, 3)) k = 4;
		if (k < 0) return false;
		*out = angle_from_k12(sign * k, s);
		return true;
	}
	return false;
}

// ---------------------------------------------------------------- funciones

static G3Err complex_func(BuiltinId id, Cx z, const G3Settings *s, Num *out)
{
	Cx r;
	bool ok = true;
	bool is_trig = (id == BI_SIN || id == BI_COS || id == BI_TAN);
	if (is_trig && s->angle == ANG_DEG) z = cx(z.re * M_PI / 180, z.im * M_PI / 180);
	switch (id) {
	case BI_SIN: r = cx_sin(z); break;
	case BI_COS: r = cx_cos(z); break;
	case BI_TAN: ok = cx_tan(z, &r); break;
	case BI_ASIN: ok = cx_asin(z, &r); break;
	case BI_ACOS: ok = cx_acos(z, &r); break;
	case BI_ATAN: ok = cx_atan(z, &r); break;
	case BI_SINH: r = cx_sinh(z); break;
	case BI_COSH: r = cx_cosh(z); break;
	case BI_TANH: ok = cx_tanh(z, &r); break;
	case BI_ASINH: ok = cx_asinh(z, &r); break;
	case BI_ACOSH: ok = cx_acosh(z, &r); break;
	case BI_ATANH: ok = cx_atanh(z, &r); break;
	case BI_LN: ok = cx_log(z, &r); break;
	case BI_LOG:
		ok = cx_log(z, &r);
		if (ok) r = cx(r.re / M_LN10, r.im / M_LN10);
		break;
	case BI_EXP: r = cx_exp(z); break;
	case BI_SQRT: r = cx_sqrt(z); break;
	default: return E_TYPE;
	}
	if (!ok) return E_DOMAIN;
	if ((id == BI_ASIN || id == BI_ACOS || id == BI_ATAN) && s->angle == ANG_DEG)
		r = cx(r.re * 180 / M_PI, r.im * 180 / M_PI);
	return fin_cx(r, out);
}

G3Err num_func1(BuiltinId id, const Num *a, const G3Settings *s, Num *out)
{
	G3Err err = E_OK;
	switch (id) {
	// --- funciones complejas específicas ---
	case BI_RE: *out = a->kind == NUM_COMPLEX ? num_real(a->re) : *a; return E_OK;
	case BI_IM: *out = a->kind == NUM_COMPLEX ? num_real(a->im) : num_int(0); return E_OK;
	case BI_CONJ: *out = a->kind == NUM_COMPLEX ? num_complex(a->re, -a->im) : *a; return E_OK;
	case BI_ARG: {
		if (a->kind != NUM_COMPLEX) {
			int sg = num_sign(a);
			if (sg == 0) return E_DOMAIN;
			if (sg > 0) { *out = num_int(0); return E_OK; }
			*out = s->angle == ANG_DEG ? num_int(180) : num_pi();
			return E_OK;
		}
		double t = cx_arg(num_to_cx(a));
		return fin_real(s->angle == ANG_DEG ? t * 180 / M_PI : t, out);
	}
	case BI_ABS:
		if (a->kind == NUM_EXACT) { *out = *a; if (out->p < 0) out->p = -out->p; return E_OK; }
		if (a->kind == NUM_COMPLEX) return fin_real(cx_abs(num_to_cx(a)), out);
		return fin_real(fabs(a->re), out);
	case BI_APPROX:
		*out = num_approx(a);
		return E_OK;
	default: break;
	}

	// --- casos exactos ---
	if (a->kind == NUM_EXACT) {
		switch (id) {
		case BI_SIN: case BI_COS: case BI_TAN: case BI_SEC: case BI_CSC: case BI_COT:
			if (exact_trig(id, a, s, out, &err)) return err;
			break;
		case BI_ASIN: case BI_ACOS: case BI_ATAN:
			if (exact_inverse_trig(id, a, s, out)) return E_OK;
			break;
		case BI_SQRT:
			if (a->p >= 0 && num_is_rational(a) && exact_sqrt_rat(coef(a), out)) return E_OK;
			break;
		case BI_CBRT:
			if (num_is_rational(a) && exact_kroot_rat(coef(a), 3, out)) return E_OK;
			break;
		case BI_LN:
			if (num_is_rational(a) && a->p == 1 && a->q == 1) { *out = num_int(0); return E_OK; }
			break;
		case BI_EXP:
			if (a->p == 0) { *out = num_int(1); return E_OK; }
			break;
		case BI_LOG:
			if (num_is_rational(a) && a->p > 0) {
				// log10 exacto de potencias de 10
				int64_t v = a->q == 1 ? a->p : a->q;
				int64_t other = a->q == 1 ? a->q : a->p;
				if (other == 1) {
					int k = 0;
					while (v > 1 && v % 10 == 0) { v /= 10; k++; }
					if (v == 1) { *out = num_int(a->q == 1 ? k : -k); return E_OK; }
				}
			}
			break;
		case BI_FLOOR: case BI_CEIL: case BI_ROUND:
			if (num_is_rational(a)) {
				int64_t p = a->p, q = a->q, fl = p / q;
				if ((p % q) != 0 && p < 0) fl--;
				if (id == BI_FLOOR) { *out = num_int(fl); return E_OK; }
				if (id == BI_CEIL) { *out = num_int(fl + ((p % q) != 0)); return E_OK; }
				// round: mitad hacia fuera de cero
				Rat frac;
				Rat flr = {fl, 1};
				rat_sub(coef(a), flr, &frac);
				Rat h = {1, 2};
				int c = rat_cmp(frac, h);
				int64_t r = fl;
				if (c > 0 || (c == 0 && p > 0)) r = fl + 1;
				*out = num_int(r);
				return E_OK;
			} else {
				double v = num_to_double(a);
				double r = id == BI_FLOOR ? floor(v) : (id == BI_CEIL ? ceil(v) : round(v));
				if (fabs(r) < 9e15) { *out = num_int((int64_t)r); return E_OK; }
			}
			break;
		case BI_SIGN:
			*out = num_int(num_sign(a));
			return E_OK;
		case BI_RAD: {
			Num f = make_exact_raw(1, 180, 1, 1);
			return num_mul(a, &f, out);
		}
		case BI_DEG: {
			Num f = make_exact_raw(180, 1, 1, -1);
			return num_mul(a, &f, out);
		}
		case BI_FACT:
			return num_fact(a, out);
		default: break;
		}
	}

	if (a->kind == NUM_COMPLEX) {
		switch (id) {
		case BI_FLOOR: case BI_CEIL: case BI_ROUND: case BI_SIGN: case BI_GAMMA: case BI_FACT:
		case BI_RAD: case BI_DEG: case BI_SEC: case BI_CSC: case BI_COT: case BI_CBRT:
			return E_TYPE;
		default:
			return complex_func(id, num_to_cx(a), s, out);
		}
	}

	double x = num_to_double(a);
	double r = rf_unary(id, x, s->angle, &err);
	if (err == E_DOMAIN && s->complex_mode) {
		switch (id) {
		case BI_SQRT: case BI_LN: case BI_LOG: case BI_ASIN: case BI_ACOS:
		case BI_ACOSH: case BI_ATANH:
			return complex_func(id, cx(x, 0), s, out);
		default: break;
		}
	}
	if (err) return err;
	return fin_real(r, out);
}

static bool both_int(const Num *a, const Num *b, int64_t *x, int64_t *y)
{
	return num_is_int(a, x) && num_is_int(b, y);
}

int num_cmp(const Num *a, const Num *b)
{
	if (num_is_rational(a) && num_is_rational(b)) return rat_cmp(coef(a), coef(b));
	double x = num_to_double(a), y = num_to_double(b);
	return x < y ? -1 : (x > y ? 1 : 0);
}

G3Err num_func2(BuiltinId id, const Num *a, const Num *b, const G3Settings *s, Num *out)
{
	int64_t x, y;
	G3Err err = E_OK;
	if (id == BI_POLAR) {
		if (!num_is_real(a) || !num_is_real(b)) return E_TYPE;
		double t = num_to_double(b);
		if (s->angle == ANG_DEG) t *= M_PI / 180;
		return fin_cx(cx_polar(num_to_double(a), t), out);
	}
	if (id == BI_LOG && (a->kind == NUM_COMPLEX || b->kind == NUM_COMPLEX)) {
		Num la, lb;
		if ((err = num_func1(BI_LN, a, s, &la))) return err;
		if ((err = num_func1(BI_LN, b, s, &lb))) return err;
		return num_div(&la, &lb, out);
	}
	if (!num_is_real(a) || !num_is_real(b)) return E_TYPE;

	switch (id) {
	case BI_ROOT:
		if (num_is_int(b, &y) && y > 0 && a->kind == NUM_EXACT) {
			Num e = num_rat(1, y);
			return num_pow(a, &e, s, out);
		}
		break;
	case BI_ROUND:
		if (num_is_rational(a) && num_is_int(b, &y) && y >= 0 && y <= 15) {
			int64_t f;
			if (i64_pow(10, y, &f)) {
				Num fn = num_int(f), t, r;
				if (!num_mul(a, &fn, &t) && t.kind == NUM_EXACT &&
				    !num_func1(BI_ROUND, &t, s, &r) && !num_div(&r, &fn, out))
					return E_OK;
			}
		}
		break;
	case BI_MOD:
		if (num_is_rational(a) && num_is_rational(b)) {
			if (num_is_zero(b)) return E_DIV0;
			Num q, fq, m;
			if (!num_div(a, b, &q) && !num_func1(BI_FLOOR, &q, s, &fq) &&
			    !num_mul(b, &fq, &m) && !num_sub(a, &m, out) && out->kind == NUM_EXACT)
				return E_OK;
		}
		break;
	case BI_GCD:
	case BI_LCM:
		if (!both_int(a, b, &x, &y)) return E_DOMAIN;
		{
			int64_t g = rat_gcd(x, y);
			if (id == BI_GCD) { *out = num_int(g); return E_OK; }
			if (g == 0) { *out = num_int(0); return E_OK; }
			int64_t l;
			if (!i64_mul(x / g, y, &l)) return E_OVERFLOW;
			*out = num_int(l < 0 ? -l : l);
			return E_OK;
		}
	case BI_NCR:
	case BI_NPR:
		if (both_int(a, b, &x, &y)) {
			if (x < 0 || y < 0 || y > x) return E_DOMAIN;
			Rat r = {1, 1};
			bool ok = true;
			if (id == BI_NCR) {
				int64_t k = y > x - y ? x - y : y;
				for (int64_t i = 1; i <= k && ok; i++) {
					Rat f;
					ok = rat_make(x - k + i, i, &f) && rat_mul(r, f, &r);
				}
			} else {
				for (int64_t i = 0; i < y && ok; i++) {
					Rat f = {x - i, 1};
					ok = rat_mul(r, f, &r);
				}
			}
			if (ok) { *out = num_int(r.p); return E_OK; }
		}
		break;
	case BI_MIN:
		*out = num_cmp(a, b) <= 0 ? *a : *b;
		return E_OK;
	case BI_MAX:
		*out = num_cmp(a, b) >= 0 ? *a : *b;
		return E_OK;
	case BI_LOG:
		if (num_is_rational(a) && num_is_rational(b) && a->p > 0 && b->p > 0) {
			// log_b(a) exacto si a = b^k con k entero pequeño
			Num pw = num_int(1);
			for (int k = 0; k <= 62; k++) {
				if (num_cmp(&pw, a) == 0) { *out = num_int(k); return E_OK; }
				Num t;
				if (num_mul(&pw, b, &t) || t.kind != NUM_EXACT) break;
				if (num_cmp(&t, &pw) <= 0) break;
				pw = t;
			}
		}
		break;
	default: break;
	}
	double r = rf_binary(id, num_to_double(a), num_to_double(b), s->angle, &err);
	if (err) return err;
	return fin_real(r, out);
}
