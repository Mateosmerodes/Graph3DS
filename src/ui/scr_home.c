// Pantalla de inicio por categorías (estilo calculadora Casio): cuadrícula de 3x3
// y, en las categorías con varias opciones, una lista de opciones y plantillas.
#include "ui/app.h"
#include "ui/theme.h"
#include "ui/catalog.h"
#include "platform/gfx.h"
#include <stdio.h>
#include <string.h>

#define GRID_Y 26
#define TILE_W 102
#define TILE_H 62
#define TILE_GAP 3
#define LIST_Y 48
#define ROW_H 24
#define LIST_VIS 7

static float tile_x(int c) { return 4 + (c % 3) * (TILE_W + TILE_GAP); }
static float tile_y(int c) { return GRID_Y + (c / 3) * (TILE_H + TILE_GAP); }

static void run_action(App *a, int act, const CatItem *it)
{
	HomeState *h = &a->home;
	switch (act) {
	case CAT_GO_CALC: app_set_mode(a, MODE_CALC); break;
	case CAT_GO_2D: app_set_mode(a, MODE_GRAPH2D); break;
	case CAT_GO_3D: app_set_mode(a, MODE_GRAPH3D); break;
	case CAT_GO_EQ: app_set_mode(a, MODE_EQUATION); break;
	case CAT_GO_MAT: app_set_mode(a, MODE_MATRIX); break;
	case CAT_GO_AREA: g2_area_open(a); break;
	case CAT_OV_VARS: app_open_overlay(a, OV_VARS); break;
	case CAT_OV_HISTORY: app_open_overlay(a, OV_HISTORY); break;
	case CAT_OV_SETTINGS: app_open_overlay(a, OV_SETTINGS); break;
	case CAT_OV_HELP: app_open_overlay(a, OV_HELP); break;
	case CAT_CALC_TMPL:
	case CAT_EQ_TMPL:
		if (it->complex && !a->cfg.s.complex_mode) {
			a->cfg.s.complex_mode = true;
			app_mark_dirty(a);
			app_toast(a, "Modo complejo activado");
		}
		if (act == CAT_EQ_TMPL) { eq_preset(a, it->tmpl); break; }
		ed_set(&a->calc.ed, it->tmpl);
		a->calc.recall = -1;
		app_set_mode(a, MODE_CALC);
		if (!(it->complex && a->toast_t > 0)) app_toast(a, "Ejemplo escrito: c\xC3\xA1mbialo o pulsa EXE");
		break;
	default: break;
	}
	(void)h;
}

static void open_cat(App *a, int c)
{
	HomeState *h = &a->home;
	const Category *k = &CATEGORIES[c];
	h->cat = c;
	if (k->nitems == 0) { run_action(a, k->act, NULL); return; }
	h->in_list = true;
	h->item = 0;
	h->scroll = 0;
}

static void open_item(App *a, int i)
{
	const Category *k = &CATEGORIES[a->home.cat];
	if (i < 0 || i >= k->nitems) return;
	a->home.item = i;
	run_action(a, k->items[i].act, &k->items[i]);
}

void home_update(App *a, const Input *in)
{
	HomeState *h = &a->home;
	if (h->cat < 0 || h->cat >= CAT_N) h->cat = 0;
	if (!h->in_list) {
		int c = h->cat;
		if (in->rep & KEY_DLEFT) c = c % 3 ? c - 1 : c + 2;
		if (in->rep & KEY_DRIGHT) c = c % 3 < 2 ? c + 1 : c - 2;
		if (in->rep & KEY_DUP) c = (c + CAT_N - 3) % CAT_N;
		if (in->rep & KEY_DDOWN) c = (c + 3) % CAT_N;
		h->cat = c;
		if (in->down & KEY_A) { open_cat(a, c); return; }
		if (in->t_down)
			for (int i = 0; i < CAT_N; i++)
				if (touch_in(in, tile_x(i), tile_y(i), TILE_W, TILE_H)) { open_cat(a, i); return; }
		return;
	}
	const Category *k = &CATEGORIES[h->cat];
	if (in->rep & KEY_DUP) h->item = (h->item + k->nitems - 1) % k->nitems;
	if (in->rep & KEY_DDOWN) h->item = (h->item + 1) % k->nitems;
	if (h->item < h->scroll) h->scroll = h->item;
	if (h->item >= h->scroll + LIST_VIS) h->scroll = h->item - LIST_VIS + 1;
	if (in->down & KEY_B) { h->in_list = false; return; }
	if (in->down & KEY_A) { open_item(a, h->item); return; }
	if (in->t_down) {
		if (touch_in(in, 0, 24, BOT_W, 22)) { h->in_list = false; return; }
		for (int r = 0; r < LIST_VIS; r++) {
			int i = h->scroll + r;
			if (i >= k->nitems) break;
			if (touch_in(in, 0, LIST_Y + r * ROW_H, BOT_W - 14, ROW_H - 2)) { open_item(a, i); return; }
		}
		// barra de desplazamiento: arriba / abajo
		if (touch_in(in, BOT_W - 14, LIST_Y, 14, LIST_VIS * ROW_H / 2) && h->scroll > 0) h->scroll--;
		else if (touch_in(in, BOT_W - 14, LIST_Y + LIST_VIS * ROW_H / 2, 14, LIST_VIS * ROW_H / 2) &&
		         h->scroll + LIST_VIS < k->nitems) h->scroll++;
	}
}

void home_draw_top(App *a)
{
	HomeState *h = &a->home;
	const Category *k = &CATEGORIES[h->cat];
	gfx_rect(0, 0, TOP_W, SCR_H, COL_BG);
	draw_status_bar(a, "Graph3DS   Inicio");
	// etiqueta técnica (número de categoría), icono grande y nombre
	char num[12];
	snprintf(num, sizeof num, "%02d", h->cat + 1);
	gfx_cut_rect(14, 32, 92, 66, CUT_L, COL_PANEL);
	gfx_text(20, 35, 0.36f, COL_FAINT, AL_LEFT, num);
	gfx_text(60, 52, TS_LARGE, COL_TEXT, AL_CENTER, k->icon);
	gfx_slant_bar(14, 98, 40, 3, COL_RUST);
	gfx_text(120, 34, 0.36f, COL_FAINT, AL_LEFT, h->in_list ? "CATEGOR\xC3\x8D" "A  /  OPCI\xC3\x93" "N" : "CATEGOR\xC3\x8D" "A");
	gfx_text(120, 46, TS_LARGE, COL_TEXT, AL_LEFT, k->name);
	gfx_text_wrap(120, 72, TS_SMALL, COL_DIM, TOP_W - 132, k->desc);
	float y = 114;
	if (h->in_list) {
		const CatItem *it = &k->items[h->item];
		gfx_rect(14, y, TOP_W - 28, 1, COL_LINE);
		gfx_text(14, y + 8, TS_NORMAL, COL_TEXT, AL_LEFT, it->label);
		float yy = gfx_text_wrap(14, y + 30, TS_SMALL, COL_DIM, TOP_W - 28, it->desc);
		if (it->tmpl) {
			char b[160];
			snprintf(b, sizeof b, "Ejemplo:  %s", it->tmpl);
			if (yy < y + 50) yy = y + 50;
			gfx_cut_rect(14, yy + 6, TOP_W - 28, 24, CUT_M, COL_PANEL);
			gfx_rect(14, yy + 6, 2, 24 - CUT_M, COL_RUST);
			gfx_text_fit(22, yy + 10, TS_NORMAL, COL_ACCENT, AL_LEFT, TOP_W - 44, b);
			gfx_text(14, yy + 36, 0.36f, COL_FAINT, AL_LEFT,
			         it->act == CAT_EQ_TMPL ? "Se abre Ecuaciones con el ejemplo resuelto." :
			         "Se escribe en la calculadora; EXE lo calcula.");
		}
	} else if (k->nitems) {
		gfx_rect(14, y, TOP_W - 28, 1, COL_LINE);
		for (int i = 0; i < k->nitems && i < 8; i++)
			gfx_text_fit(22, y + 8 + i * 15, TS_SMALL, COL_DIM, AL_LEFT, TOP_W - 40, k->items[i].label);
	}
	gfx_text(TOP_W / 2, SCR_H - 16, 0.36f, COL_FAINT, AL_CENTER, "L/R o las pesta\xC3\xB1" "as: cambiar de modo   START: men\xC3\xBA");
}

void home_draw_bottom(App *a)
{
	HomeState *h = &a->home;
	draw_tabs(a);
	if (!h->in_list) {
		for (int i = 0; i < CAT_N; i++) {
			const Category *k = &CATEGORIES[i];
			float x = tile_x(i), y = tile_y(i);
			bool f = i == h->cat;
			char num[12];
			snprintf(num, sizeof num, "%02d", i + 1);
			gfx_cut_rect(x, y, TILE_W, TILE_H, CUT_M, f ? COL_PANEL3 : COL_PANEL);
			if (f) gfx_cut_frame(x, y, TILE_W, TILE_H, CUT_M, 2, COL_RUST);
			gfx_text(x + 5, y + 3, 0.32f, f ? COL_ACCENT : COL_FAINT, AL_LEFT, num);
			gfx_text(x + TILE_W / 2, y + 12, TS_NORMAL, f ? COL_ACCENT : COL_TEXT, AL_CENTER, k->icon);
			gfx_text_fit(x + TILE_W / 2, y + 40, TS_SMALL, f ? COL_TEXT : COL_DIM, AL_CENTER, TILE_W - 6, k->name);
		}
		draw_hints("Cruceta: elegir   A o tocar: abrir   L/R: modos   START: men\xC3\xBA");
		return;
	}
	const Category *k = &CATEGORIES[h->cat];
	gfx_rect(0, 24, BOT_W, 22, COL_PANEL);
	gfx_text(8, 27, TS_SMALL, COL_ACCENT, AL_LEFT, "<");
	gfx_text_fit(22, 27, TS_SMALL, COL_TEXT, AL_LEFT, BOT_W - 90, k->name);
	gfx_text(BOT_W - 8, 27, TS_SMALL, COL_DIM, AL_RIGHT, "B: volver");
	for (int r = 0; r < LIST_VIS; r++) {
		int i = h->scroll + r;
		if (i >= k->nitems) break;
		float y = LIST_Y + r * ROW_H;
		bool f = i == h->item;
		gfx_rect(0, y, BOT_W - 14, ROW_H - 2, f ? COL_PANEL3 : COL_PANEL);
		if (f) gfx_rect(0, y, 3, ROW_H - 2, COL_RUST);
		char n[12];
		snprintf(n, sizeof n, "%d", i + 1);
		gfx_text(14, y + 4, TS_SMALL, COL_FAINT, AL_CENTER, n);
		gfx_text_fit(28, y + 4, TS_SMALL, COL_TEXT, AL_LEFT, BOT_W - 48, k->items[i].label);
	}
	// barra de desplazamiento
	if (k->nitems > LIST_VIS) {
		float th = LIST_VIS * ROW_H - 2;
		gfx_rect(BOT_W - 10, LIST_Y, 6, th, COL_BG2);
		float bh = th * LIST_VIS / k->nitems, by = LIST_Y + th * h->scroll / k->nitems;
		gfx_rect(BOT_W - 10, by, 6, bh, COL_RUST);
	}
	draw_hints("Cruceta: elegir   A o tocar: abrir   B: volver");
}
