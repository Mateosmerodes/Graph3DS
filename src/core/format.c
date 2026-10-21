#include "core/format.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

static void strip_zeros(char *s)
{
	char *dot = strchr(s, '.');
	if (!dot) return;
	char *e = s + strlen(s) - 1;
	while (e > dot && *e == '0') *e-- = 0;
	if (e == dot) *e = 0;
}

void fmt_double(double v, int digits, char *buf, size_t n)
{
	if (digits < 1) digits = 1;
	if (digits > 17) digits = 17;
	if (isnan(v)) { snprintf(buf, n, "NaN"); return; }
	if (isinf(v)) { snprintf(buf, n, v > 0 ? "Inf" : "-Inf"); return; }
	if (v == 0) { snprintf(buf, n, "0"); return; }
	double a = fabs(v);
	char tmp[64];
	// redondeo previo a 'digits' cifras para decidir el formato
	snprintf(tmp, sizeof tmp, "%.*e", digits - 1, a);
	double r = strtod(tmp, NULL);
	if (r >= 1e10 || r < 1e-6) {
		char *e = strchr(tmp, 'e');
		int ex = e ? atoi(e + 1) : 0;
		if (e) *e = 0;
		strip_zeros(tmp);
		snprintf(buf, n, "%s%sE%d", v < 0 ? "-" : "", tmp, ex);
		return;
	}
	int mag = (int)floor(log10(r));
	int dec = digits - 1 - mag;
	if (dec < 0) dec = 0;
	if (dec > 20) dec = 20;
	snprintf(tmp, sizeof tmp, "%.*f", dec, a);
	strip_zeros(tmp);
	if (!strcmp(tmp, "0")) { snprintf(buf, n, "0"); return; }
	snprintf(buf, n, "%s%s", v < 0 ? "-" : "", tmp);
}

void fmt_exact(const Num *a, bool pretty, char *buf, size_t n)
{
	const char *sq = pretty ? "\xE2\x88\x9A" : "sqrt(";
	const char *pi = pretty ? "\xCF\x80" : "pi";
	char num[96], den[64];
	int64_t p = a->p < 0 ? -a->p : a->p;
	bool neg = a->p < 0;
	int k = a->pik;

	// numerador: |p| · √rad · π^k (k>0)
	num[0] = 0;
	bool has_factor = a->rad != 1 || k > 0;
	size_t L = 0;
	if (p != 1 || !has_factor) L += snprintf(num + L, sizeof num - L, "%lld", (long long)p);
	if (a->rad != 1) {
		if (!pretty && L) L += snprintf(num + L, sizeof num - L, "*");
		L += snprintf(num + L, sizeof num - L, pretty ? "%s%lld" : "%s%lld)", sq, (long long)a->rad);
	}
	if (k > 0) {
		if (!pretty && L) L += snprintf(num + L, sizeof num - L, "*");
		L += snprintf(num + L, sizeof num - L, "%s", pi);
		if (k > 1) L += snprintf(num + L, sizeof num - L, "^%d", k);
	}
	// denominador: q · π^|k| (k<0)
	den[0] = 0;
	size_t D = 0;
	bool den_q = a->q != 1, den_pi = k < 0;
	if (den_q) D += snprintf(den + D, sizeof den - D, "%lld", (long long)a->q);
	if (den_pi) {
		if (!pretty && D) D += snprintf(den + D, sizeof den - D, "*");
		D += snprintf(den + D, sizeof den - D, "%s", pi);
		if (k < -1) D += snprintf(den + D, sizeof den - D, "^%d", -k);
	}
	const char *sg = neg ? "-" : "";
	if (!D) snprintf(buf, n, "%s%s", sg, num);
	else if (den_q && den_pi) snprintf(buf, n, "%s%s/(%s)", sg, num, den);
	else snprintf(buf, n, "%s%s/%s", sg, num, den);
}

void fmt_num(const Num *a, const G3Settings *s, bool pretty, bool prefer_exact, char *buf, size_t n)
{
	int dg = s ? s->digits : 10;
	if (a->kind == NUM_EXACT && prefer_exact) { fmt_exact(a, pretty, buf, n); return; }
	if (a->kind != NUM_COMPLEX) { fmt_double(num_to_double(a), dg, buf, n); return; }
	char r[48], i[48];
	double re = a->re, im = a->im;
	// limpieza de ruido de redondeo en la visualización (p.ej. e^(iπ))
	double m = fmax(fabs(re), fabs(im));
	if (fabs(re) < 1e-14 * m) re = 0;
	if (fabs(im) < 1e-14 * m) im = 0;
	if (s && s->cfmt == CPLX_POLAR) {
		double mod = hypot(re, im), th = atan2(im, re);
		fmt_double(mod, dg, r, sizeof r);
		if (s->angle == ANG_DEG) {
			fmt_double(th * 180 / M_PI, dg, i, sizeof i);
			snprintf(buf, n, pretty ? "%s\xE2\x88\xA0%s\xC2\xB0" : "polar(%s,%s)", r, i);
		} else {
			fmt_double(th, dg, i, sizeof i);
			snprintf(buf, n, pretty ? "%s\xE2\x88\xA0%s" : "polar(%s,%s)", r, i);
		}
		return;
	}
	if (im == 0) { fmt_double(re, dg, buf, n); return; }
	fmt_double(fabs(im), dg, i, sizeof i);
	const char *ip = strcmp(i, "1") ? i : "";
	if (re == 0) { snprintf(buf, n, "%s%si", im < 0 ? "-" : "", ip); return; }
	fmt_double(re, dg, r, sizeof r);
	snprintf(buf, n, "%s%s%si", r, im < 0 ? "-" : "+", ip);
}

void fmt_num_store(const Num *a, char *buf, size_t n)
{
	if (a->kind == NUM_EXACT) { fmt_exact(a, false, buf, n); return; }
	char r[40], i[40];
	fmt_double(a->re, 17, r, sizeof r);
	if (a->kind == NUM_REAL) { snprintf(buf, n, "%s", r); return; }
	fmt_double(a->im, 17, i, sizeof i);
	snprintf(buf, n, "(%s+(%s)*i)", r, i);
}
