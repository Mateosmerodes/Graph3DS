#include "test.h"
#include <time.h>

int t_pass = 0, t_fail = 0;
const char *t_suite = "";
static int s_pass, s_fail;

static void suite_end(void)
{
	if (t_suite[0]) printf("   -> %d superadas, %d fallidas\n", t_pass - s_pass, t_fail - s_fail);
}

void t_suite_begin(const char *name)
{
	suite_end();
	t_suite = name;
	s_pass = t_pass;
	s_fail = t_fail;
	printf("== %s\n", name);
}

void test_parser(void);
void test_arith(void);
void test_exact(void);
void test_complex(void);
void test_matrix(void);
void test_equation(void);
void test_calculus(void);
void test_symbols(void);
void test_graph(void);
void test_storage(void);
void test_editor(void);
void test_poly(void);
void test_eigen(void);
void test_eigen_calc(void);
void test_complex2(void);
void test_vectors(void);
void test_curves(void);
void test_area(void);
void test_catalog(void);

int main(void)
{
	setvbuf(stdout, NULL, _IONBF, 0);
	clock_t t0 = clock();
	test_parser();
	test_arith();
	test_exact();
	test_complex();
	test_matrix();
	test_equation();
	test_calculus();
	test_symbols();
	test_graph();
	test_storage();
	test_editor();
	test_poly();
	test_eigen();
	test_eigen_calc();
	test_complex2();
	test_vectors();
	test_curves();
	test_area();
	test_catalog();
	suite_end();
	double ms = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC;
	printf("\nRESUMEN: %d superadas, %d fallidas (%.0f ms)\n", t_pass, t_fail, ms);
	return t_fail ? 1 : 0;
}
