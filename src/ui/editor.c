#include "ui/editor.h"
#include <string.h>

static bool is_cont(char c) { return ((unsigned char)c & 0xC0) == 0x80; }

void ed_clear(Editor *e)
{
	e->buf[0] = 0;
	e->len = e->cur = 0;
}

void ed_set(Editor *e, const char *s)
{
	g3_strlcpy(e->buf, s, sizeof e->buf);
	e->len = (int)strlen(e->buf);
	// no dejar un carácter UTF-8 partido al truncar: se localiza el inicio del
	// último carácter y se elimina si le faltan bytes de continuación
	if (e->len > 0) {
		int st = e->len - 1;
		while (st > 0 && is_cont(e->buf[st])) st--;
		unsigned char lead = (unsigned char)e->buf[st];
		int need = lead < 0x80 ? 1 : lead >= 0xF0 ? 4 : lead >= 0xE0 ? 3 : 2;
		if (e->len - st < need) {
			e->len = st;
			e->buf[st] = 0;
		}
	}
	e->cur = e->len;
}

bool ed_insert(Editor *e, const char *s)
{
	int n = (int)strlen(s);
	if (e->len + n > G3_EXPR_MAX) return false;
	memmove(e->buf + e->cur + n, e->buf + e->cur, (size_t)(e->len - e->cur + 1));
	memcpy(e->buf + e->cur, s, (size_t)n);
	e->len += n;
	e->cur += n;
	return true;
}

void ed_backspace(Editor *e)
{
	if (e->cur == 0) return;
	int st = e->cur - 1;
	while (st > 0 && is_cont(e->buf[st])) st--;
	memmove(e->buf + st, e->buf + e->cur, (size_t)(e->len - e->cur + 1));
	e->len -= e->cur - st;
	e->cur = st;
}

void ed_left(Editor *e)
{
	if (e->cur == 0) return;
	e->cur--;
	while (e->cur > 0 && is_cont(e->buf[e->cur])) e->cur--;
}

void ed_right(Editor *e)
{
	if (e->cur >= e->len) return;
	e->cur++;
	while (e->cur < e->len && is_cont(e->buf[e->cur])) e->cur++;
}

void ed_home(Editor *e) { e->cur = 0; }
void ed_end(Editor *e) { e->cur = e->len; }
