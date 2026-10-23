#include "core/g3.h"
#include <string.h>

static const char *const err_names[E_COUNT] = {
	"OK",
	"Error de sintaxis",
	"Division por cero",
	"Fuera del dominio",
	"Desbordamiento",
	"Resultado no finito",
	"Dimensiones incompatibles",
	"Matriz singular",
	"Tipo no valido",
	"No definido",
	"Argumentos incorrectos",
	"Demasiado complejo",
	"Recursion o ciclo",
	"No converge",
	"Sin memoria",
	"Nombre no valido",
};

const char *g3_err_name(G3Err e)
{
	return ((unsigned)e < (unsigned)E_COUNT) ? err_names[e] : "Error";
}

void g3_settings_default(G3Settings *s)
{
	s->angle = ANG_RAD;
	s->complex_mode = false;
	s->cfmt = CPLX_AUTO;
	s->digits = 10;
	s->tol = 1e-10;
	s->max_iter = 100;
	s->symbolic = false;
}

void arena_init(Arena *a, void *buf, size_t size)
{
	a->buf = (uint8_t *)buf;
	a->size = size;
	a->used = 0;
	a->failed = false;
}

void *arena_alloc(Arena *a, size_t n)
{
	size_t off = (a->used + 7u) & ~(size_t)7u;
	if (off > a->size || n > a->size - off) {
		a->failed = true;
		return NULL;
	}
	a->used = off + n;
	return a->buf + off;
}

void arena_reset(Arena *a)
{
	a->used = 0;
	a->failed = false;
}

char *arena_strdup(Arena *a, const char *s)
{
	size_t n = strlen(s) + 1;
	char *d = (char *)arena_alloc(a, n);
	if (d) memcpy(d, s, n);
	return d;
}

size_t g3_strlcpy(char *dst, const char *src, size_t n)
{
	size_t len = strlen(src);
	if (n) {
		size_t c = len < n - 1 ? len : n - 1;
		memcpy(dst, src, c);
		dst[c] = '\0';
	}
	return len;
}
