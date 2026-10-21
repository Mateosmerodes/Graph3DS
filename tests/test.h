// Mini marco de pruebas (sin dependencias).
#ifndef G3_TEST_H
#define G3_TEST_H

#include <stdio.h>
#include <string.h>
#include <math.h>

extern int t_pass, t_fail;
extern const char *t_suite;

void t_suite_begin(const char *name);
#define SUITE(name) t_suite_begin(name)

#define CHECK(cond) do { \
	if (cond) t_pass++; \
	else { t_fail++; printf("FALLO %s:%d [%s] %s\n", __FILE__, __LINE__, t_suite, #cond); } \
} while (0)

#define CHECK_MSG(cond, ...) do { \
	if (cond) t_pass++; \
	else { t_fail++; printf("FALLO %s:%d [%s] %s -- ", __FILE__, __LINE__, t_suite, #cond); printf(__VA_ARGS__); printf("\n"); } \
} while (0)

// tolerancia explícita: |a-b| <= tol·max(1,|b|)
#define CHECK_NEAR(a, b, tol) do { \
	double _a = (a), _b = (b); \
	if (fabs(_a - _b) <= (tol) * fmax(1.0, fabs(_b))) t_pass++; \
	else { t_fail++; printf("FALLO %s:%d [%s] %s = %.17g, esperado %.17g (tol %g)\n", __FILE__, __LINE__, t_suite, #a, _a, _b, (double)(tol)); } \
} while (0)

#define CHECK_STR(a, b) do { \
	const char *_a = (a), *_b = (b); \
	if (!strcmp(_a, _b)) t_pass++; \
	else { t_fail++; printf("FALLO %s:%d [%s] \"%s\" != esperado \"%s\"\n", __FILE__, __LINE__, t_suite, _a, _b); } \
} while (0)

#endif
