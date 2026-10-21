#include "helpers.h"
#include <stdio.h>
#include <math.h>

G3Settings TS;
SymTable TST;
CalcResult TR;
static uint8_t arena_buf[512 * 1024];
static Arena TA;
static char out[1024];

void th_reset(void)
{
	g3_settings_default(&TS);
	symtab_free(&TST);
	symtab_init(&TST);
}

static void run(const char *src)
{
	arena_init(&TA, arena_buf, sizeof arena_buf);
	calc_execute(src, &TS, &TST, &TA, &TR);
}

const char *ev(const char *src)
{
	run(src);
	if (TR.err) { snprintf(out, sizeof out, "ERR:%d", (int)TR.err); return out; }
	fmt_value(&TR.v, &TS, false, true, out, sizeof out);
	return out;
}

const char *evp(const char *src)
{
	run(src);
	if (TR.err) { snprintf(out, sizeof out, "ERR:%d", (int)TR.err); return out; }
	fmt_value(&TR.v, &TS, true, true, out, sizeof out);
	return out;
}

double evd(const char *src)
{
	run(src);
	if (TR.err || TR.v.kind != VAL_NUM || TR.v.n.kind == NUM_COMPLEX) return NAN;
	return num_to_double(&TR.v.n);
}

G3Err everr(const char *src)
{
	run(src);
	return TR.err;
}
