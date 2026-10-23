#include "core/builtins.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define C BF_COMPILE
#define S BF_SPECIAL
#define M BF_MATRIX

static const BuiltinInfo table[] = {
	{"sin", BI_SIN, 1, 1, C, "sin(x)"},
	{"cos", BI_COS, 1, 1, C, "cos(x)"},
	{"tan", BI_TAN, 1, 1, C, "tan(x)"},
	{"asin", BI_ASIN, 1, 1, C, "asin(x)"},
	{"acos", BI_ACOS, 1, 1, C, "acos(x)"},
	{"atan", BI_ATAN, 1, 1, C, "atan(x)"},
	{"sinh", BI_SINH, 1, 1, C, "sinh(x)"},
	{"cosh", BI_COSH, 1, 1, C, "cosh(x)"},
	{"tanh", BI_TANH, 1, 1, C, "tanh(x)"},
	{"asinh", BI_ASINH, 1, 1, C, "asinh(x)"},
	{"acosh", BI_ACOSH, 1, 1, C, "acosh(x)"},
	{"atanh", BI_ATANH, 1, 1, C, "atanh(x)"},
	{"ln", BI_LN, 1, 1, C, "ln(x)"},
	{"log", BI_LOG, 1, 2, C, "log(x) o log(x,b)"},
	{"exp", BI_EXP, 1, 1, C, "exp(x)"},
	{"sqrt", BI_SQRT, 1, 1, C, "sqrt(x)"},
	{"cbrt", BI_CBRT, 1, 1, C, "cbrt(x)"},
	{"abs", BI_ABS, 1, 1, C | M, "abs(x)"},
	{"floor", BI_FLOOR, 1, 1, C, "floor(x)"},
	{"ceil", BI_CEIL, 1, 1, C, "ceil(x)"},
	{"sign", BI_SIGN, 1, 1, C, "sign(x)"},
	{"rad", BI_RAD, 1, 1, C, "rad(grados)"},
	{"deg", BI_DEG, 1, 1, C, "deg(radianes)"},
	{"gamma", BI_GAMMA, 1, 1, C, "gamma(x)"},
	{"fact", BI_FACT, 1, 1, C, "fact(n)"},
	{"sec", BI_SEC, 1, 1, C, "sec(x)"},
	{"csc", BI_CSC, 1, 1, C, "csc(x)"},
	{"cot", BI_COT, 1, 1, C, "cot(x)"},
	{"root", BI_ROOT, 2, 2, C, "root(x,n)"},
	{"round", BI_ROUND, 1, 2, C, "round(x[,dec])"},
	{"mod", BI_MOD, 2, 2, C, "mod(a,b)"},
	{"gcd", BI_GCD, 2, 2, 0, "gcd(a,b)"},
	{"lcm", BI_LCM, 2, 2, 0, "lcm(a,b)"},
	{"nCr", BI_NCR, 2, 2, C, "nCr(n,k)"},
	{"nPr", BI_NPR, 2, 2, C, "nPr(n,k)"},
	{"min", BI_MIN, 2, 2, C, "min(a,b)"},
	{"max", BI_MAX, 2, 2, C, "max(a,b)"},
	{"atan2", BI_ATAN2, 2, 2, C, "atan2(y,x)"},
	{"re", BI_RE, 1, 1, 0, "re(z)"},
	{"im", BI_IM, 1, 1, 0, "im(z)"},
	{"conj", BI_CONJ, 1, 1, 0, "conj(z)"},
	{"arg", BI_ARG, 1, 1, 0, "arg(z)"},
	{"polar", BI_POLAR, 2, 2, 0, "polar(r,ang)"},
	{"topolar", BI_TOPOLAR, 1, 1, 0, "topolar(z)"},
	{"torect", BI_TORECT, 1, 1, 0, "torect(z)"},
	{"det", BI_DET, 1, 1, M, "det(A)"},
	{"inv", BI_INV, 1, 1, M, "inv(A)"},
	{"trans", BI_TRANS, 1, 1, M, "trans(A)"},
	{"ident", BI_IDENT, 1, 1, M, "ident(n)"},
	{"dot", BI_DOT, 2, 2, M, "dot(u,v)"},
	{"cross", BI_CROSS, 2, 2, M, "cross(u,v)"},
	{"norm", BI_NORM, 1, 1, M, "norm(v)"},
	{"linsolve", BI_LINSOLVE, 2, 2, M, "linsolve(A,b)"},
	{"rref", BI_RREF, 1, 1, M, "rref(A)"},
	{"rank", BI_RANK, 1, 1, M, "rank(A)"},
	{"trace", BI_TRACE, 1, 1, M, "trace(A)"},
	{"zeros", BI_ZEROS, 2, 2, M, "zeros(f,c)"},
	{"charpoly", BI_CHARPOLY, 1, 1, M, "charpoly(A)"},
	{"eigvals", BI_EIGVALS, 1, 1, M, "eigvals(A)"},
	{"unit", BI_UNIT, 1, 1, M, "unit(v)"},
	{"angle", BI_ANGLE, 2, 2, M, "angle(u,v)"},
	{"deriv", BI_DERIV, 3, 3, S | C, "deriv(expr,x,x0)"},
	{"integ", BI_INTEG, 4, 4, S | C, "integ(expr,x,a,b)"},
	{"solve", BI_SOLVE, 3, 3, S, "solve(expr,x,x0)"},
	{"bisect", BI_BISECT, 4, 4, S, "bisect(expr,x,a,b)"},
	{"sum", BI_SUM, 4, 4, S | C, "sum(expr,k,a,b)"},
	{"prod", BI_PROD, 4, 4, S | C, "prod(expr,k,a,b)"},
	{"diff", BI_DIFF, 2, 2, S, "diff(expr,x)"},
	{"grad", BI_GRAD, 2, 3, S, "grad(f,[x,y,z][,punto])"},
	{"div", BI_DIV, 2, 3, S, "div([P,Q,R],[x,y,z][,punto])"},
	{"rot", BI_ROT, 2, 3, S, "rot([P,Q,R],[x,y,z][,punto])"},
	{"curl", BI_ROT, 2, 3, S, "curl([P,Q,R],[x,y,z][,punto])"},
	{"frac", BI_FRAC, 1, 1, 0, "frac(x)"},
	{"approx", BI_APPROX, 1, 1, M, "approx(x)"},
};

#undef C
#undef S
#undef M

const BuiltinInfo *builtin_find(const char *name)
{
	for (size_t i = 0; i < sizeof table / sizeof table[0]; i++)
		if (strcmp(table[i].name, name) == 0) return &table[i];
	return NULL;
}

const BuiltinInfo *builtin_get(BuiltinId id)
{
	for (size_t i = 0; i < sizeof table / sizeof table[0]; i++)
		if (table[i].id == id) return &table[i];
	return NULL;
}

ConstId const_find(const char *name)
{
	if (!strcmp(name, "pi") || !strcmp(name, "\xCF\x80")) return CONST_PI;
	if (!strcmp(name, "e")) return CONST_E;
	if (!strcmp(name, "i")) return CONST_I;
	return CONST_NONE;
}

bool name_reserved(const char *name)
{
	return builtin_find(name) || const_find(name) != CONST_NONE ||
	       !strcmp(name, "Ans");
}

// ------------------------------------------------------------------------

static double to_rad(double x, AngleMode a) { return a == ANG_DEG ? x * (M_PI / 180.0) : x; }
static double from_rad(double x, AngleMode a) { return a == ANG_DEG ? x * (180.0 / M_PI) : x; }

static double dom(G3Err *err)
{
	if (err && *err == E_OK) *err = E_DOMAIN;
	return NAN;
}

// reduce el ruido de redondeo en sin/cos para múltiplos exactos de 90 grados
static double trig_clean(double v)
{
	return fabs(v) < 1e-15 ? 0.0 : v;
}

double rf_fact(double n, G3Err *err)
{
	if (n != floor(n)) {
		double g = tgamma(n + 1.0);
		if (!isfinite(g)) return dom(err);
		return g;
	}
	if (n < 0) return dom(err);
	if (n > 170) {
		if (err && *err == E_OK) *err = E_OVERFLOW;
		return INFINITY;
	}
	double r = 1;
	for (int i = 2; i <= (int)n; i++) r *= i;
	return r;
}

double rf_pow(double a, double b, G3Err *err)
{
	if (a == 0 && b < 0) {
		if (err && *err == E_OK) *err = E_DIV0;
		return NAN;
	}
	if (a < 0 && b != floor(b)) {
		// raíz impar real de un negativo: (-8)^(1/3) = -2 cuando 1/b es entero impar
		double inv = 1.0 / b;
		double ri = round(inv);
		if (fabs(inv - ri) < 1e-12 && fmod(fabs(ri), 2.0) == 1.0)
			return -pow(-a, b);
		return dom(err);
	}
	return pow(a, b);
}

double rf_unary(BuiltinId id, double x, AngleMode ang, G3Err *err)
{
	double r;
	switch (id) {
	case BI_SIN: return trig_clean(sin(to_rad(x, ang)));
	case BI_COS: return trig_clean(cos(to_rad(x, ang)));
	case BI_TAN: {
		double t = to_rad(x, ang);
		double c = cos(t);
		if (fabs(c) < 1e-15) return dom(err);
		return trig_clean(sin(t)) / c;
	}
	case BI_SEC: { double c = trig_clean(cos(to_rad(x, ang))); if (c == 0) return dom(err); return 1.0 / c; }
	case BI_CSC: { double s = trig_clean(sin(to_rad(x, ang))); if (s == 0) return dom(err); return 1.0 / s; }
	case BI_COT: { double s = trig_clean(sin(to_rad(x, ang))); if (s == 0) return dom(err); return trig_clean(cos(to_rad(x, ang))) / s; }
	case BI_ASIN: if (x < -1 || x > 1) return dom(err); return from_rad(asin(x), ang);
	case BI_ACOS: if (x < -1 || x > 1) return dom(err); return from_rad(acos(x), ang);
	case BI_ATAN: return from_rad(atan(x), ang);
	case BI_SINH: return sinh(x);
	case BI_COSH: return cosh(x);
	case BI_TANH: return tanh(x);
	case BI_ASINH: return asinh(x);
	case BI_ACOSH: if (x < 1) return dom(err); return acosh(x);
	case BI_ATANH: if (x <= -1 || x >= 1) return dom(err); return atanh(x);
	case BI_LN: if (x <= 0) return dom(err); return log(x);
	case BI_LOG: if (x <= 0) return dom(err); return log10(x);
	case BI_EXP: return exp(x);
	case BI_SQRT: if (x < 0) return dom(err); return sqrt(x);
	case BI_CBRT: return cbrt(x);
	case BI_ABS: return fabs(x);
	case BI_FLOOR: return floor(x);
	case BI_CEIL: return ceil(x);
	case BI_SIGN: return x > 0 ? 1.0 : (x < 0 ? -1.0 : 0.0);
	case BI_RAD: return x * (M_PI / 180.0);
	case BI_DEG: return x * (180.0 / M_PI);
	case BI_GAMMA:
		if (x <= 0 && x == floor(x)) return dom(err);
		r = tgamma(x);
		return r;
	case BI_FACT: return rf_fact(x, err);
	case BI_ROUND: return round(x);
	default: return dom(err);
	}
}

double rf_binary(BuiltinId id, double a, double b, AngleMode ang, G3Err *err)
{
	switch (id) {
	case BI_LOG: // log(x, base)
		if (a <= 0 || b <= 0 || b == 1) return dom(err);
		return log(a) / log(b);
	case BI_ROOT: {
		if (b == 0) return dom(err);
		return rf_pow(a, 1.0 / b, err);
	}
	case BI_ROUND: {
		if (b != floor(b) || b < 0 || b > 15) return dom(err);
		double f = pow(10.0, b);
		return round(a * f) / f;
	}
	case BI_MOD:
		if (b == 0) { if (err && *err == E_OK) *err = E_DIV0; return NAN; }
		return a - b * floor(a / b);
	case BI_MIN: return a < b ? a : b;
	case BI_MAX: return a > b ? a : b;
	case BI_ATAN2: return from_rad(atan2(a, b), ang);
	case BI_NCR:
	case BI_NPR: {
		if (a != floor(a) || b != floor(b) || a < 0 || b < 0 || b > a) return dom(err);
		double r = 1;
		if (id == BI_NCR) {
			if (b > a - b) b = a - b;
			for (int i = 1; i <= (int)b; i++) r = r * (a - b + i) / i;
			return round(r);
		}
		for (int i = 0; i < (int)b; i++) r *= (a - i);
		return r;
	}
	default: return dom(err);
	}
}
