#include "test.h"
#include <time.h>

int t_pass = 0, t_fail = 0;
const char *t_suite = "";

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
	double ms = 1000.0 * (double)(clock() - t0) / CLOCKS_PER_SEC;
	printf("\nRESUMEN: %d superadas, %d fallidas (%.0f ms)\n", t_pass, t_fail, ms);
	return t_fail ? 1 : 0;
}
