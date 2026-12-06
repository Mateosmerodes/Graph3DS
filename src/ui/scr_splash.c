// Pantalla de arranque: logotipo Esmerodes (arriba) y nombre de la aplicación (abajo).
// Dura ~1,8 s; cualquier botón o toque la cierra (con un fundido corto).
#include "ui/app.h"
#include "ui/theme.h"
#include "platform/gfx.h"
#include <stdio.h>

#define FADE 12        // fotogramas de fundido de entrada y de salida

static float clamp01(float v) { return v < 0 ? 0 : (v > 1 ? 1 : v); }

// opacidad del fotograma actual (entrada, mantenimiento, salida)
static float splash_alpha(const App *a)
{
	int f = SPLASH_FRAMES - a->splash;
	float in = clamp01((float)f / FADE), out = clamp01((float)a->splash / FADE);
	return in < out ? in : out;
}

static u32 with_alpha(u32 c, float k)
{
	u32 al = (u32)((float)(c >> 24) * k + 0.5f);
	return (c & 0x00FFFFFFu) | (al << 24);
}

void splash_update(App *a, const Input *in)
{
	if (a->splash <= 0) return;
	// saltar: pasa directamente al fundido de salida
	if ((in->down || in->t_down) && a->splash > FADE) a->splash = FADE;
	a->splash--;
}

void splash_draw_top(App *a)
{
	float k = splash_alpha(a);
	const float cx = TOP_W / 2, cy = 108, ww = 260;
	gfx_brand_wordmark(cx, cy, with_alpha(COL_TEXT, k));
	// línea de óxido que se traza bajo el logotipo (desaceleración final)
	int f = SPLASH_FRAMES - a->splash;
	float p = clamp01((float)(f - 8) / 48);
	p = 1 - (1 - p) * (1 - p) * (1 - p);
	if (p > 0) gfx_slant_bar(cx - ww / 2, cy + 28, ww * p, 3, with_alpha(COL_RUST, k));
}

void splash_draw_bottom(App *a)
{
	float k = splash_alpha(a);
	gfx_text(BOT_W / 2, 92, TS_HUGE, with_alpha(COL_TEXT, k), AL_CENTER, "Graph3DS");
	gfx_text(BOT_W / 2, 126, TS_SMALL, with_alpha(COL_DIM, k), AL_CENTER,
	         "CALCULADORA CIENT\xC3\x8D" "FICA GR\xC3\x81" "FICA");
	gfx_text(BOT_W / 2, SCR_H - 22, 0.36f, with_alpha(COL_FAINT, k), AL_CENTER, "v" G3_VERSION);
}
