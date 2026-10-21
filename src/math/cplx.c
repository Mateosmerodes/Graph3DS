#include "math/cplx.h"
#include <math.h>

Cx cx_add(Cx a, Cx b) { return cx(a.re + b.re, a.im + b.im); }
Cx cx_sub(Cx a, Cx b) { return cx(a.re - b.re, a.im - b.im); }
Cx cx_mul(Cx a, Cx b) { return cx(a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re); }
Cx cx_conj(Cx a) { return cx(a.re, -a.im); }

bool cx_div(Cx a, Cx b, Cx *out)
{
	if (b.re == 0 && b.im == 0) return false;
	// algoritmo de Smith: evita desbordamientos intermedios
	if (fabs(b.re) >= fabs(b.im)) {
		double r = b.im / b.re, d = b.re + b.im * r;
		*out = cx((a.re + a.im * r) / d, (a.im - a.re * r) / d);
	} else {
		double r = b.re / b.im, d = b.re * r + b.im;
		*out = cx((a.re * r + a.im) / d, (a.im * r - a.re) / d);
	}
	return true;
}

double cx_abs(Cx a) { return hypot(a.re, a.im); }
double cx_arg(Cx a) { return (a.re == 0 && a.im == 0) ? 0.0 : atan2(a.im, a.re); }

Cx cx_exp(Cx a)
{
	double m = exp(a.re);
	if (a.im == 0) return cx(m, 0);
	return cx(m * cos(a.im), m * sin(a.im));
}

bool cx_log(Cx a, Cx *out)
{
	if (a.re == 0 && a.im == 0) return false;
	*out = cx(log(cx_abs(a)), cx_arg(a));
	return true;
}

Cx cx_sqrt(Cx a)
{
	if (a.re == 0 && a.im == 0) return cx(0, 0);
	if (a.im == 0) {
		if (a.re > 0) return cx(sqrt(a.re), 0);
		return cx(0, sqrt(-a.re));   // rama principal: sqrt(-4) = 2i
	}
	double m = cx_abs(a);
	double re = sqrt(0.5 * (m + a.re));
	double im = copysign(sqrt(0.5 * (m - a.re)), a.im);
	return cx(re, im);
}

Cx cx_powi(Cx a, long n)
{
	Cx r = cx(1, 0);
	while (n > 0) {
		if (n & 1) r = cx_mul(r, a);
		a = cx_mul(a, a);
		n >>= 1;
	}
	return r;
}

bool cx_pow(Cx a, Cx b, Cx *out)
{
	if (a.re == 0 && a.im == 0) {
		if (b.re > 0) { *out = cx(0, 0); return true; }
		return false;
	}
	if (b.im == 0 && b.re == floor(b.re) && fabs(b.re) <= 64) {
		long n = (long)b.re;
		Cx r = cx_powi(a, n < 0 ? -n : n);
		if (n < 0) return cx_div(cx(1, 0), r, out);
		*out = r;
		return true;
	}
	Cx l;
	cx_log(a, &l);
	*out = cx_exp(cx_mul(b, l));
	return true;
}

Cx cx_sin(Cx a) { return cx(sin(a.re) * cosh(a.im), cos(a.re) * sinh(a.im)); }
Cx cx_cos(Cx a) { return cx(cos(a.re) * cosh(a.im), -sin(a.re) * sinh(a.im)); }
bool cx_tan(Cx a, Cx *out) { return cx_div(cx_sin(a), cx_cos(a), out); }
Cx cx_sinh(Cx a) { return cx(sinh(a.re) * cos(a.im), cosh(a.re) * sin(a.im)); }
Cx cx_cosh(Cx a) { return cx(cosh(a.re) * cos(a.im), sinh(a.re) * sin(a.im)); }
bool cx_tanh(Cx a, Cx *out) { return cx_div(cx_sinh(a), cx_cosh(a), out); }

// asin z = -i ln(iz + sqrt(1 - z^2))
bool cx_asin(Cx a, Cx *out)
{
	Cx iz = cx(-a.im, a.re);
	Cx s = cx_sqrt(cx_sub(cx(1, 0), cx_mul(a, a)));
	Cx l;
	if (!cx_log(cx_add(iz, s), &l)) return false;
	*out = cx(l.im, -l.re);
	return true;
}

// acos z = pi/2 - asin z
bool cx_acos(Cx a, Cx *out)
{
	Cx s;
	if (!cx_asin(a, &s)) return false;
	*out = cx(1.57079632679489661923 - s.re, -s.im);
	return true;
}

// atan z = (i/2) (ln(1 - iz) - ln(1 + iz))
bool cx_atan(Cx a, Cx *out)
{
	Cx iz = cx(-a.im, a.re), l1, l2;
	if (!cx_log(cx_sub(cx(1, 0), iz), &l1)) return false;
	if (!cx_log(cx_add(cx(1, 0), iz), &l2)) return false;
	Cx d = cx_sub(l1, l2);
	*out = cx(-0.5 * d.im, 0.5 * d.re);
	return true;
}

// asinh z = ln(z + sqrt(z^2 + 1))
bool cx_asinh(Cx a, Cx *out)
{
	return cx_log(cx_add(a, cx_sqrt(cx_add(cx_mul(a, a), cx(1, 0)))), out);
}

// acosh z = ln(z + sqrt(z+1) sqrt(z-1))
bool cx_acosh(Cx a, Cx *out)
{
	Cx s = cx_mul(cx_sqrt(cx_add(a, cx(1, 0))), cx_sqrt(cx_sub(a, cx(1, 0))));
	return cx_log(cx_add(a, s), out);
}

// atanh z = 0.5 (ln(1+z) - ln(1-z))
bool cx_atanh(Cx a, Cx *out)
{
	Cx l1, l2;
	if (!cx_log(cx_add(cx(1, 0), a), &l1)) return false;
	if (!cx_log(cx_sub(cx(1, 0), a), &l2)) return false;
	Cx d = cx_sub(l1, l2);
	*out = cx(0.5 * d.re, 0.5 * d.im);
	return true;
}

Cx cx_polar(double r, double t) { return cx(r * cos(t), r * sin(t)); }
