// Pruebas de valores/vectores propios y raíces de polinomios.
#include "test.h"
#include "helpers.h"
#include "math/eigen.h"
#include "math/matrix.h"

static uint8_t ebuf[256 * 1024];
static EigenResult R;
static PolyRoots PR;

static G3Err eig(const char *src)
{
	ev(src);
	if (TR.err || TR.v.kind != VAL_MAT) return TR.err ? TR.err : E_TYPE;
	Arena a;
	arena_init(&a, ebuf, sizeof ebuf);
	// la matriz vive en la arena de helpers: se copia antes de reutilizarla
	static uint8_t mcopy[4096];
	Matrix *m = (Matrix *)mcopy;
	memcpy(m, TR.v.m, mat_bytes(TR.v.m->rows, TR.v.m->cols));
	char msg[96];
	return eigen_compute(&a, &TS, m, &R, msg, sizeof msg);
}

static const EigVal *find_val(double re, double im)
{
	for (int i = 0; i < R.count; i++) {
		Cx z = root_value(&R.v[i].re, &R.v[i].re2, &R.v[i].im, R.v[i].complex);
		if (fabs(z.re - re) < 1e-7 && fabs(z.im - im) < 1e-7) return &R.v[i];
	}
	return NULL;
}

static const char *vec_str(const Num *v, int n)
{
	static char out[128];
	size_t L = 0;
	char el[32];
	out[L++] = '[';
	for (int i = 0; i < n; i++) {
		fmt_num(&v[i], &TS, false, true, el, sizeof el);
		L += (size_t)snprintf(out + L, sizeof out - L, "%s%s", i ? "," : "", el);
	}
	snprintf(out + L, sizeof out - L, "]");
	return out;
}

static G3Err roots(const double *re, const double *im, int deg)
{
	Num c[EIG_MAX + 1];
	// enteros exactos (como los produce el analizador); el resto, decimal/complejo
	for (int k = 0; k <= deg; k++) {
		double i = im ? im[k] : 0;
		c[k] = (i == 0 && re[k] == floor(re[k]) && fabs(re[k]) < 1e15) ? num_int((int64_t)re[k]) : num_complex(re[k], i);
	}
	return poly_roots_num(c, deg, &TS, &PR);
}

void test_eigen(void)
{
	SUITE("matrices: valores y vectores propios");
	th_reset();
	const EigVal *v;
	// diagonal
	CHECK(eig("[2,0;0,3]") == E_OK && R.count == 2 && !R.any_numeric);
	CHECK((v = find_val(2, 0)) && v->exact && v->nvec == 1);
	if (v) CHECK_STR(vec_str(v->vec[0], 2), "[1,0]");
	// simétrica: 1 y 3, vectores enteros primitivos
	CHECK(eig("[2,1;1,2]") == E_OK && R.count == 2);
	CHECK((v = find_val(1, 0)) && v->exact);
	if (v) { CHECK_STR(vec_str(v->vec[0], 2), "[1,-1]"); CHECK(v->residual < 1e-12); }
	CHECK((v = find_val(3, 0)) && v->exact);
	if (v) CHECK_STR(vec_str(v->vec[0], 2), "[1,1]");
	// polinomio característico exacto: p(λ) = λ^2 - 5λ - 2
	CHECK(eig("[1,2;3,4]") == E_OK && R.poly_exact);
	{
		char b[32];
		fmt_num(&R.poly[1], &TS, false, true, b, sizeof b); CHECK_STR(b, "-5");
		fmt_num(&R.poly[0], &TS, false, true, b, sizeof b); CHECK_STR(b, "-2");
	}
	// (5 ± √33)/2: exactos en forma base + radical; vectores aproximados verificados
	CHECK((v = find_val((5 + sqrt(33.0)) / 2, 0)) && v->exact && !num_is_zero(&v->re2));
	if (v) CHECK(v->residual < 1e-9);
	CHECK((v = find_val((5 - sqrt(33.0)) / 2, 0)) && v->exact);
	// rotación: ±i complejos (exactos); sin vectores
	CHECK(eig("[0,-1;1,0]") == E_OK && R.count == 2);
	CHECK((v = find_val(0, 1)) && v->complex && v->exact && v->nvec == 0);
	CHECK(find_val(0, -1) != NULL);
	CHECK(strstr(R.note, "complejos") != NULL);
	// defectiva: λ = 2 doble con un solo vector propio
	CHECK(eig("[2,1;0,2]") == E_OK && R.count == 1);
	CHECK((v = find_val(2, 0)) && v->mult == 2 && v->nvec == 1);
	if (v) CHECK_STR(vec_str(v->vec[0], 2), "[1,0]");
	// nula 3x3: λ = 0 triple con 3 vectores
	CHECK(eig("zeros(3,3)") == E_OK && R.count == 1 && R.v[0].mult == 3 && R.v[0].nvec == 3);
	// 3x3 con raíces racionales 1, 2, 11
	CHECK(eig("[2,0,0;0,3,4;0,4,9]") == E_OK && R.count == 3 && !R.any_numeric);
	CHECK((v = find_val(11, 0)) && v->exact);
	if (v) CHECK_STR(vec_str(v->vec[0], 3), "[0,1,2]");
	CHECK(find_val(1, 0) && find_val(2, 0));
	// compañera de λ^3 - 2: raíz real ∛2 y par complejo (numérico, verificado)
	CHECK(eig("[0,0,2;1,0,0;0,1,0]") == E_OK && R.count == 3 && R.any_numeric);
	CHECK((v = find_val(cbrt(2.0), 0)) && !v->exact && v->residual < 1e-9);
	CHECK(find_val(-cbrt(2.0) / 2, cbrt(2.0) * sqrt(3.0) / 2) != NULL);
	// 6x6 triangular: valores de la diagonal
	CHECK(eig("[1,2,3,4,5,6;0,2,1,1,1,1;0,0,3,1,1,1;0,0,0,4,1,1;0,0,0,0,5,1;0,0,0,0,0,6]") == E_OK);
	CHECK(R.count == 6 && !R.any_numeric && find_val(6, 0) && find_val(1, 0));
	// errores
	CHECK(eig("[1,2,3;4,5,6]") == E_DIM);

	SUITE("polinomios de grado 1 a 4 (coeficientes reales y complejos)");
	// x^4 - 1: ±1 racionales, ±i exactas
	{ double c[] = {-1, 0, 0, 0, 1}; CHECK(roots(c, NULL, 4) == E_OK && PR.count == 4 && !PR.any_numeric); }
	// coeficiente principal nulo: 0x^2 + 2x + 1 -> grado 1
	{ double c[] = {1, 2, 0}; CHECK(roots(c, NULL, 2) == E_OK && PR.count == 1);
	  CHECK_NEAR(num_to_double(&PR.r[0].re), -0.5, 1e-15); }
	// (x-1)^3 (x-2): raíz triple exacta
	{ double c[] = {-2, 7, -9, 5, -1}; CHECK(roots(c, NULL, 4) == E_OK && PR.count == 2);
	  CHECK(PR.r[0].mult + PR.r[1].mult == 4); }
	// (x-1)(x-i) = x^2 - (1+i)x + i
	{ double re[] = {0, -1, 1}, im[] = {1, -1, 0};
	  CHECK(roots(re, im, 2) == E_OK && PR.count == 2 && PR.any_numeric);
	  bool one = false, ii = false;
	  for (int i = 0; i < PR.count; i++) {
		  Cx z = root_value(&PR.r[i].re, &PR.r[i].re2, &PR.r[i].im, PR.r[i].complex);
		  if (fabs(z.re - 1) < 1e-12 && fabs(z.im) < 1e-12) one = true;
		  if (fabs(z.re) < 1e-12 && fabs(z.im - 1) < 1e-12) ii = true;
		  CHECK(PR.r[i].residual < 1e-12);
	  }
	  CHECK(one && ii); }
	// (x-1)(x-2)(x-i) = x^3 - (3+i)x^2 + (2+3i)x - 2i  (Aberth)
	{ double re[] = {0, 2, -3, 1}, im[] = {-2, 3, -1, 0};
	  CHECK(roots(re, im, 3) == E_OK && PR.count == 3);
	  bool ok = true;
	  for (int i = 0; i < PR.count; i++) if (PR.r[i].residual > 1e-10) ok = false;
	  CHECK(ok); }
	// valores grandes y pequeños: x^2 - 1e8 x + 1 (raíces muy separadas)
	{ double c[] = {1, -1e8, 1}; CHECK(roots(c, NULL, 2) == E_OK && PR.count == 2); }
	{ double c[] = {0, 0, 0}; CHECK(roots(c, NULL, 2) == E_DOMAIN); }
}

void test_eigen_calc(void)
{
	SUITE("matrices: eigvals y charpoly en la calculadora");
	th_reset();
	CHECK_STR(ev("eigvals([2,1;1,2])"), "[1;3]");
	CHECK(TR.exact);
	CHECK_STR(ev("eigvals([2,1;0,2])"), "[2;2]");
	CHECK_STR(ev("eigvals([0,-1;1,0])"), "-i, i");
	ev("eigvals([1,2;3,4])");
	CHECK(TR.err == E_OK && TR.v.kind == VAL_MAT && !TR.exact);   // (5±√33)/2: decimal, marcado
	CHECK(everr("eigvals([1,2])") == E_DIM);
	CHECK(everr("eigvals([a,b;c,d])") != E_OK);                  // simbólico: no admitido aquí
}
