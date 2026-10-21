// Editor de una línea de texto UTF-8 con cursor (sin dependencias de plataforma).
#ifndef G3_EDITOR_H
#define G3_EDITOR_H

#include "core/g3.h"

typedef struct {
	char buf[G3_EXPR_MAX + 1];
	int len;      // bytes
	int cur;      // posición del cursor (byte, siempre en frontera de carácter)
} Editor;

void ed_clear(Editor *e);
void ed_set(Editor *e, const char *s);
bool ed_insert(Editor *e, const char *s);   // false si no cabe
void ed_backspace(Editor *e);
void ed_left(Editor *e);
void ed_right(Editor *e);
void ed_home(Editor *e);
void ed_end(Editor *e);

#endif
