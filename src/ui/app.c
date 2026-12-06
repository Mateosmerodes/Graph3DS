#include "ui/app.h"
#include "ui/theme.h"
#include "platform/gfx.h"
#include "core/format.h"
#include "platform/dbglog.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

static const char *const mode_names[MODE_COUNT] = {
	"Calculadora", "Gr\xC3\xA1" "fica 2D", "Gr\xC3\xA1" "fica 3D", "Ecuaciones", "Matrices", "Inicio",
};
static const char *const tab_names[MODE_COUNT] = {
	"Calc", "2D", "3D", "Ecuac.", "Matriz", "Inicio",
};
// orden de las pestañas (y de L/R)
static const Mode TAB_ORDER[MODE_COUNT] = {MODE_HOME, MODE_CALC, MODE_GRAPH2D, MODE_GRAPH3D, MODE_EQUATION, MODE_MATRIX};

static int tab_of(Mode m)
{
	for (int i = 0; i < MODE_COUNT; i++) if (TAB_ORDER[i] == m) return i;
	return 0;
}

const char *mode_name(Mode m) { return mode_names[m]; }

static void path(App *a, char *buf, size_t n, const char *file)
{
	snprintf(buf, n, "%s/%s", a->data_dir, file);
}

void app_toast(App *a, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(a->toast, sizeof a->toast, fmt, ap);
	va_end(ap);
	a->toast_t = 150;
}

void app_mark_dirty(App *a)
{
	a->save_pending = true;
	a->save_timer = 120;   // guarda ~2 s después del último cambio
}

static void save_all(App *a, bool report)
{
	char p[96];
	bool ok = true;
	path(a, p, sizeof p, "config.ini");
	ok &= config_save(&a->cfg, p);
	path(a, p, sizeof p, "defs.txt");
	ok &= defs_save(&a->st, p);
	path(a, p, sizeof p, "history.txt");
	ok &= hist_save(&a->hist, p);
	a->st.dirty = false;
	a->hist.dirty = false;
	a->save_pending = false;
	if (report || !ok) app_toast(a, ok ? "Guardado en la tarjeta SD" : "Error al guardar en la SD");
}

void app_symbols_changed(App *a)
{
	g2_invalidate(a);
	g3_invalidate(a);
	app_mark_dirty(a);
}

void app_init(App *a)
{
	memset(a, 0, sizeof *a);
	snprintf(a->data_dir, sizeof a->data_dir, "sdmc:/3ds/Graph3DS");
	mkdir("sdmc:/3ds", 0777);
	mkdir(a->data_dir, 0777);
	config_default(&a->cfg);
	symtab_init(&a->st);
	hist_init(&a->hist);
	char p[96];
	path(a, p, sizeof p, "config.ini");
	config_load(&a->cfg, p);
	path(a, p, sizeof p, "debug.log");
	if (a->cfg.debug_log) dbg_open(p);   // solo si config.ini contiene "debug=1"
	bool n3ds = false;
	APT_CheckNew3DS(&n3ds);
	dbg_log("inicio: version %s, %s, linear libre %lu KB, render3d=%s, malla=%d, estereo=%d",
	        G3_VERSION, n3ds ? "New 3DS" : "Old 3DS", (unsigned long)(linearSpaceFree() / 1024),
	        a->cfg.render_cpu ? "cpu" : "gpu", a->cfg.mesh_n, a->cfg.stereo);
	path(a, p, sizeof p, "defs.txt");
	int loaded = 0, bad = defs_load(&a->st, &a->cfg.s, p, &loaded);
	path(a, p, sizeof p, "history.txt");
	hist_load(&a->hist, p);
	kb_init(&a->kb, 66, 156);
	ed_clear(&a->calc.ed);
	a->calc.recall = -1;
	a->mode = MODE_HOME;      // se empieza en la pantalla de categorías
	a->splash = SPLASH_FRAMES;
	a->g2.sel = 0;
	a->g2.cur_x = 0;
	a->g2.cursor_on = true;
	a->g3.yaw = 0.6f;
	a->g3.pitch = 0.45f;
	a->g3.dist = 3.2f;
	a->eq.n = 2;
	g3_strlcpy(a->eq.text, "x^2 - 5x + 6 = 0", sizeof a->eq.text);
	g3_strlcpy(a->eq.var, "x", sizeof a->eq.var);
	for (int r = 0; r < SYS_MAX; r++)
		for (int c = 0; c <= SYS_MAX; c++)
			snprintf(a->eq.cell[r][c], sizeof a->eq.cell[r][c], "%d", r == c ? 1 : 0);
	g2_invalidate(a);
	g3_invalidate(a);
	g3_render_init();
	dbg_log("inicio: listo");
	if (bad) app_toast(a, "%d definiciones no se pudieron cargar", bad);
	else if (loaded) app_toast(a, "%d definiciones cargadas", loaded);
}

void app_shutdown(App *a)
{
	save_all(a, false);
	g3_render_exit();
	symtab_free(&a->st);
}

void edit_begin(App *a, const char *title, const char *text, EditDone done, int tag)
{
	EditSession *s = &a->edit;
	s->active = true;
	g3_strlcpy(s->title, title, sizeof s->title);
	ed_set(&s->ed, text ? text : "");
	s->done = done;
	s->tag = tag;
	s->help[0] = 0;
	s->scalar_hint = false;
}

// ------------------------------------------------------------------ widgets

bool touch_in(const Input *in, float x, float y, float w, float h)
{
	return in->t_down && in->tx >= x && in->tx < x + w && in->ty >= y && in->ty < y + h;
}

void draw_button(float x, float y, float w, float h, const char *label, u32 bg, u32 fg, bool focus)
{
	gfx_cut_rect(x, y, w, h, CUT_S, bg);
	if (bg == COL_RUST) gfx_rect(x, y, w, 1, COL_RUST_HI);   // canto de la chapa
	if (focus) gfx_cut_frame(x, y, w, h, CUT_S, 2, KEY_FOCUS);
	float sz = gfx_text_width(TS_NORMAL, label) > w - 6 ? TS_SMALL : TS_NORMAL;
	gfx_text_fit(x + w / 2, y + h / 2 - gfx_line_height(sz) / 2 + 1, sz, fg, AL_CENTER, w - 4, label);
}

bool button(const Input *in, float x, float y, float w, float h, const char *label, u32 bg, bool draw_only)
{
	if (draw_only) {
		draw_button(x, y, w, h, label, bg, COL_TEXT, false);
		return false;
	}
	return touch_in(in, x, y, w, h);
}

void draw_status_bar(App *a, const char *title)
{
	gfx_rect(0, 0, TOP_W, 18, COL_BG2);
	gfx_rect(0, 18, TOP_W, 1, COL_LINE);
	gfx_brand_symbol(7, 4, 10, COL_TEXT);
	gfx_text(22, 1, TS_SMALL, COL_TEXT, AL_LEFT, title);
	char ind[96];
	const SymTable *st = &a->st;
	bool mem = symtab_get_var(st, "M") != NULL;
	snprintf(ind, sizeof ind, "%s  %s  %s%s", a->cfg.s.angle == ANG_DEG ? "DEG" : "RAD",
	         a->cfg.s.complex_mode ? "a+bi" : "Real", a->cfg.prefer_exact ? "EXACTO" : "DECIMAL",
	         mem ? "  M" : "");
	gfx_text(TOP_W - 6, 1, TS_SMALL, COL_DIM, AL_RIGHT, ind);
}

void draw_tabs(App *a)
{
	float w = (float)BOT_W / MODE_COUNT;
	gfx_rect(0, 0, BOT_W, 22, COL_BG2);
	gfx_rect(0, 21, BOT_W, 1, COL_LINE);
	for (int i = 0; i < MODE_COUNT; i++) {
		bool on = a->mode == TAB_ORDER[i];
		if (on) {
			gfx_rect(i * w, 0, w, 21, COL_PANEL2);
			gfx_slant_bar(i * w + 4, 19, w - 8, 3, COL_RUST);
		}
		gfx_text(i * w + w / 2, 3, TS_SMALL, on ? COL_TEXT : COL_DIM, AL_CENTER, tab_names[TAB_ORDER[i]]);
	}
	gfx_text(2, 3, 0.32f, COL_FAINT, AL_LEFT, "L");
	gfx_text(BOT_W - 2, 3, 0.32f, COL_FAINT, AL_RIGHT, "R");
}

void draw_hints(const char *hints)
{
	gfx_rect(0, 222, BOT_W, 18, COL_BG2);
	gfx_rect(0, 222, BOT_W, 1, COL_LINE);
	gfx_text_fit(5, 224, 0.36f, COL_DIM, AL_LEFT, BOT_W - 10, hints);
}

void draw_editor_box(const Editor *ed, float y, float h, const char *title, bool focus)
{
	gfx_rect(0, y, BOT_W, h, COL_BG2);
	gfx_cut_rect(4, y + 3, BOT_W - 8, h - 6, CUT_M, focus ? COL_PANEL2 : COL_PANEL);
	if (focus) gfx_rect(4, y + 3, 2, h - 6 - CUT_M, COL_RUST);
	if (title && *title) gfx_text(8, y + 4, 0.34f, COL_DIM, AL_LEFT, title);
	// desplazamiento horizontal para mantener visible el cursor
	float sz = TS_NORMAL, maxw = BOT_W - 20;
	char left[G3_EXPR_MAX + 1];
	memcpy(left, ed->buf, (size_t)ed->cur);
	left[ed->cur] = 0;
	float wl = gfx_text_width(sz, left);
	float wt = gfx_text_width(sz, ed->buf);
	float off = 0;
	if (wl > maxw - 10) off = wl - (maxw - 10);
	if (wt - off < maxw && off > 0) off = wt > maxw ? wt - maxw : 0;
	float tx = 10 - off, ty = y + h - 6 - gfx_line_height(sz);
	// el texto que queda fuera se tapa con los márgenes
	gfx_text(tx, ty, sz, COL_TEXT, AL_LEFT, ed->buf);
	gfx_rect(0, y, 6, h, COL_BG2);
	gfx_rect(BOT_W - 6, y, 6, h, COL_BG2);
	if (focus && ((osGetTime() / 450) & 1) == 0) gfx_rect(tx + wl, ty + 2, 2, gfx_line_height(sz) - 4, COL_ACCENT);
	if (off > 0) gfx_text(8, ty, sz, COL_ACCENT, AL_LEFT, "\xE2\x80\xB9");
}

// ------------------------------------------------------------------ sesión de edición

static void edit_update(App *a, const Input *in)
{
	EditSession *s = &a->edit;
	// botones de cabecera
	if (touch_in(in, BOT_W - 160, 0, 78, 22) || (in->down & KEY_SELECT)) { s->active = false; return; }
	bool accept = touch_in(in, BOT_W - 80, 0, 80, 22) || (in->down & KEY_X);
	const KeyDef *k = kb_update(&a->kb, in, true);
	if (k && k->act == KA_EXE) accept = true;
	else if (k) calc_insert_key(a, &s->ed, k, true);
	if (in->rep & KEY_B) {
		if (s->ed.len == 0 && (in->down & KEY_B)) { s->active = false; return; }
		ed_backspace(&s->ed);
	}
	if (in->rep & KEY_ZL || (in->cx < -100 && (a->frame & 3) == 0)) ed_left(&s->ed);
	if (in->rep & KEY_ZR || (in->cx > 100 && (a->frame & 3) == 0)) ed_right(&s->ed);
	if (accept) {
		s->active = false;
		char text[G3_EXPR_MAX + 1];
		g3_strlcpy(text, s->ed.buf, sizeof text);
		if (s->done) s->done(a, text, s->tag);
	}
}

static void edit_draw_bottom(App *a)
{
	EditSession *s = &a->edit;
	gfx_rect(0, 0, BOT_W, 22, COL_BG2);
	gfx_rect(0, 21, BOT_W, 1, COL_LINE);
	gfx_text_fit(6, 3, TS_SMALL, COL_ACCENT, AL_LEFT, BOT_W - 170, s->title);
	draw_button(BOT_W - 160, 2, 76, 18, "Cancelar", KEY_DEL_BG, COL_TEXT, false);
	draw_button(BOT_W - 80, 2, 78, 18, "Aceptar", KEY_EXE_BG, COL_ON_ACCENT, false);
	char sub[128] = "";
	if (s->scalar_hint && s->ed.len) {
		bool err;
		calc_eval_preview(a, s->ed.buf, sub, sizeof sub, &err);
	} else g3_strlcpy(sub, s->help, sizeof sub);
	draw_editor_box(&s->ed, 22, 44, sub, true);
	kb_draw(&a->kb);
	draw_hints("A:tecla  B:borrar  X:aceptar  SELECT:cancelar  Y:p\xC3\xA1gina  Circle:cursor");
}

// ------------------------------------------------------------------ bucle

void app_set_mode(App *a, Mode m)
{
	if (a->mode == m) return;
	a->mode = m;
	dbg_log("modo -> %d", (int)m);
	if (m == MODE_MATRIX) mat_enter(a);
}

void app_open_overlay(App *a, Overlay o)
{
	a->ov = o;
	a->list_sel = 0;
	a->list_scroll = 0;
	a->confirm = 0;
	if (o == OV_HISTORY && a->hist.count) a->list_sel = a->hist.count - 1;
}

static void switch_mode(App *a, int dir)
{
	app_set_mode(a, TAB_ORDER[(tab_of(a->mode) + MODE_COUNT + dir) % MODE_COUNT]);
}

void app_update(App *a, const Input *in)
{
	a->frame++;
	if (a->toast_t > 0) a->toast_t--;
	if (a->save_pending && --a->save_timer <= 0) save_all(a, false);

	if (a->splash > 0) { splash_update(a, in); return; }
	if (a->ov != OV_NONE) { ov_update(a, in); return; }
	if (in->down & KEY_START) {
		a->ov = OV_MENU;
		a->list_sel = 0;
		a->list_scroll = 0;
		a->confirm = 0;
		return;
	}
	if (a->edit.active) { edit_update(a, in); return; }
	// pestañas
	if (in->down & KEY_L) { switch_mode(a, -1); return; }
	if (in->down & KEY_R) { switch_mode(a, 1); return; }
	if (in->t_down && in->ty < 22) {
		int t = in->tx * MODE_COUNT / BOT_W;
		if (t >= 0 && t < MODE_COUNT) app_set_mode(a, TAB_ORDER[t]);
		return;
	}
	switch (a->mode) {
	case MODE_CALC: calc_update(a, in); break;
	case MODE_GRAPH2D: g2_update(a, in); break;
	case MODE_GRAPH3D: g3_update(a, in); break;
	case MODE_EQUATION: eq_update(a, in); break;
	case MODE_MATRIX: mat_update(a, in); break;
	case MODE_HOME: home_update(a, in); break;
	default: break;
	}
}

static void draw_top_mode(App *a, int eye, float iod)
{
	switch (a->mode) {
	case MODE_CALC: calc_draw_top(a); break;
	case MODE_GRAPH2D: g2_draw_top(a); break;
	case MODE_GRAPH3D: g3_draw_top(a, eye, iod); break;
	case MODE_EQUATION: eq_draw_top(a); break;
	case MODE_MATRIX: mat_draw_top(a); break;
	case MODE_HOME: home_draw_top(a); break;
	default: break;
	}
}

void app_draw(App *a)
{
	if (a->splash > 0) {
		gfx_set_stereo(false);
		gfx_begin_top(0, COL_BG);
		splash_draw_top(a);
		gfx_begin_bottom(COL_BG);
		splash_draw_bottom(a);
		return;
	}
	bool st3d = a->mode == MODE_GRAPH3D && a->cfg.stereo && a->ov == OV_NONE;
	gfx_set_stereo(st3d);
	float slider = st3d ? gfx_slider() : 0.0f;
	int eyes = slider > 0.0f ? 2 : 1;
	for (int eye = 0; eye < eyes; eye++) {
		// separación entre ojos: deslizador x intensidad elegida (0.2..1, limitada)
		float depth = fminf(1.0f, fmaxf(0.2f, a->cfg.stereo_depth));
		float sep = slider * depth / 3.0f;
		float iod = eyes == 2 ? (eye == 0 ? -sep : sep) : 0.0f;
		gfx_begin_top(eye, COL_BG);
		if (a->ov != OV_NONE) ov_draw_top(a);
		else draw_top_mode(a, eye, iod);
	}
	gfx_begin_bottom(COL_BG);
	if (a->ov != OV_NONE) ov_draw_bottom(a);
	else if (a->edit.active) edit_draw_bottom(a);
	else {
		switch (a->mode) {
		case MODE_CALC: calc_draw_bottom(a); break;
		case MODE_GRAPH2D: g2_draw_bottom(a); break;
		case MODE_GRAPH3D: g3_draw_bottom(a); break;
		case MODE_EQUATION: eq_draw_bottom(a); break;
		case MODE_MATRIX: mat_draw_bottom(a); break;
		case MODE_HOME: home_draw_bottom(a); break;
		default: break;
		}
	}
	if (a->toast_t > 0) {
		float w = gfx_text_width(TS_SMALL, a->toast) + 16;
		if (w > BOT_W - 10) w = BOT_W - 10;
		gfx_cut_rect((BOT_W - w) / 2, 26, w, 20, CUT_M, COL_OVERLAY);
		gfx_cut_frame((BOT_W - w) / 2, 26, w, 20, CUT_M, 1, COL_LINE);
		gfx_rect((BOT_W - w) / 2, 26, 2, 20 - CUT_M, COL_RUST);
		gfx_text_fit(BOT_W / 2, 28, TS_SMALL, COL_TEXT, AL_CENTER, w - 10, a->toast);
	}
}

// guardado explícito desde el menú
void app_save_now(App *a) { save_all(a, true); }

// Arena temporal compartida para evaluaciones (se reinicia en cada uso)
static uint8_t scratch_buf[768 * 1024];
static Arena scratch;

Arena *app_scratch(void)
{
	arena_init(&scratch, scratch_buf, sizeof scratch_buf);
	return &scratch;
}
