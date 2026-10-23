#include "platform/dbglog.h"
#include <3ds.h>
#include <stdarg.h>
#include <stdio.h>

static char log_path[96];
static int remaining = 400;

void dbg_open(const char *path)
{
	snprintf(log_path, sizeof log_path, "%s", path);
	FILE *f = fopen(log_path, "w");
	if (f) {
		fprintf(f, "Graph3DS debug log\n");
		fclose(f);
	}
}

void dbg_budget(int n) { remaining = n; }

void dbg_log(const char *fmt, ...)
{
	if (!log_path[0] || remaining <= 0) return;
	remaining--;
	FILE *f = fopen(log_path, "a");
	if (!f) return;
	fprintf(f, "[%llu] ", (unsigned long long)osGetTime());
	va_list ap;
	va_start(ap, fmt);
	vfprintf(f, fmt, ap);
	va_end(ap);
	fputc('\n', f);
	fclose(f);   // se cierra para que quede escrito aunque después haya un fallo
}
