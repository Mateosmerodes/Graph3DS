#include "storage/history.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void hist_init(History *h)
{
	memset(h, 0, sizeof *h);
	h->next_seq = 1;
}

// los campos se guardan separados por tabuladores: se eliminan de los textos
static void clean_copy(char *dst, const char *src, size_t n)
{
	size_t i = 0;
	for (; src && src[i] && i + 1 < n; i++) {
		char c = src[i];
		dst[i] = (c == '\t' || c == '\n' || c == '\r') ? ' ' : c;
	}
	dst[i] = 0;
}

void hist_add(History *h, const char *expr, const char *result, const char *approx,
              AngleMode angle, bool exact, bool is_error, int fmt)
{
	int slot;
	if (h->count < HIST_MAX) {
		slot = (h->start + h->count) % HIST_MAX;
		h->count++;
	} else {
		slot = h->start;                 // se descarta la más antigua
		h->start = (h->start + 1) % HIST_MAX;
	}
	HistEntry *e = &h->e[slot];
	memset(e, 0, sizeof *e);
	e->seq = h->next_seq++;
	e->angle = (uint8_t)angle;
	e->exact = exact;
	e->is_error = is_error;
	e->fmt = (uint8_t)fmt;
	clean_copy(e->expr, expr, sizeof e->expr);
	clean_copy(e->result, result, sizeof e->result);
	clean_copy(e->approx, approx, sizeof e->approx);
	h->dirty = true;
}

void hist_set_note(History *h, const char *note)
{
	if (!h->count) return;
	HistEntry *e = &h->e[(h->start + h->count - 1) % HIST_MAX];
	clean_copy(e->note, note, sizeof e->note);
}

const HistEntry *hist_get(const History *h, int i)
{
	if (i < 0 || i >= h->count) return NULL;
	return &h->e[(h->start + i) % HIST_MAX];
}

bool hist_delete(History *h, int i)
{
	if (i < 0 || i >= h->count) return false;
	for (int k = i; k < h->count - 1; k++)
		h->e[(h->start + k) % HIST_MAX] = h->e[(h->start + k + 1) % HIST_MAX];
	h->count--;
	h->dirty = true;
	return true;
}

void hist_clear(History *h)
{
	uint32_t seq = h->next_seq;
	hist_init(h);
	h->next_seq = seq;
	h->dirty = true;
}

// Formato (una línea por entrada, campos separados por TAB):
//   seq  angulo(R|D)  exacto(0|1)  error(0|1)  fmt(0|1)  expresion  resultado  aproximacion  nota
bool hist_save(const History *h, const char *path)
{
	FILE *f = fopen(path, "w");
	if (!f) return false;
	fprintf(f, "# Graph3DS historial v1\n");
	for (int i = 0; i < h->count; i++) {
		const HistEntry *e = hist_get(h, i);
		fprintf(f, "%lu\t%c\t%d\t%d\t%d\t%s\t%s\t%s\t%s\n", (unsigned long)e->seq, e->angle == ANG_DEG ? 'D' : 'R',
		        e->exact, e->is_error, e->fmt, e->expr, e->result, e->approx, e->note);
	}
	bool ok = !ferror(f);
	if (fclose(f) != 0) ok = false;
	return ok;
}

static char *field(char **s)
{
	char *start = *s;
	if (!start) return NULL;
	char *t = strchr(start, '\t');
	if (t) { *t = 0; *s = t + 1; }
	else {
		char *nl = strpbrk(start, "\r\n");
		if (nl) *nl = 0;
		*s = NULL;
	}
	return start;
}

bool hist_load(History *h, const char *path)
{
	FILE *f = fopen(path, "r");
	if (!f) return false;
	hist_init(h);
	static char line[G3_EXPR_MAX + 400];
	while (fgets(line, sizeof line, f)) {
		if (line[0] == '#' || line[0] == '\n') continue;
		char *s = line;
		char *seq = field(&s), *ang = field(&s), *ex = field(&s), *er = field(&s), *fm = field(&s);
		char *expr = field(&s), *res = field(&s), *ap = field(&s), *nt = field(&s);
		if (!seq || !ang || !ex || !er || !fm || !expr || !res) continue;   // línea dañada: se ignora
		hist_add(h, expr, res, ap ? ap : "", ang[0] == 'D' ? ANG_DEG : ANG_RAD, atoi(ex) != 0, atoi(er) != 0, atoi(fm));
		if (nt) hist_set_note(h, nt);
		unsigned long sq = strtoul(seq, NULL, 10);
		HistEntry *last = &h->e[(h->start + h->count - 1) % HIST_MAX];
		last->seq = (uint32_t)sq;
		if (sq >= h->next_seq) h->next_seq = (uint32_t)sq + 1;
	}
	fclose(f);
	h->dirty = false;
	return true;
}
