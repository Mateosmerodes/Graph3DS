#include "platform/gfx.h"
#include "brand_t3x.h"     // generado por tex3ds desde gfx/brand.t3s
#include "brand.h"
#include <string.h>
#include <stdio.h>

#define DISPLAY_TRANSFER_FLAGS \
	(GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(0) | GX_TRANSFER_RAW_COPY(0) | \
	 GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) | GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGB8) | \
	 GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO))

static C3D_RenderTarget *top_l, *top_r, *bottom;
static C2D_TextBuf tbuf;
static bool stereo;
static C2D_SpriteSheet brand_sheet;

void gfx_init(void)
{
	gfxInitDefault();
	gfxSet3D(false);
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE * 2);
	// muchas líneas por fotograma (gráficas): objetos de sobra
	C2D_Init(24000);
	C2D_Prepare();
	top_l = C3D_RenderTargetCreate(SCR_H, TOP_W, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
	top_r = C3D_RenderTargetCreate(SCR_H, TOP_W, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
	bottom = C3D_RenderTargetCreate(SCR_H, BOT_W, GPU_RB_RGBA8, GPU_RB_DEPTH24_STENCIL8);
	C3D_RenderTargetSetOutput(top_l, GFX_TOP, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);
	C3D_RenderTargetSetOutput(top_r, GFX_TOP, GFX_RIGHT, DISPLAY_TRANSFER_FLAGS);
	C3D_RenderTargetSetOutput(bottom, GFX_BOTTOM, GFX_LEFT, DISPLAY_TRANSFER_FLAGS);
	tbuf = C2D_TextBufNew(12288);
	brand_sheet = C2D_SpriteSheetLoadFromMem(brand_t3x, brand_t3x_size);   // NULL: sin logotipo
}

void gfx_exit(void)
{
	if (brand_sheet) C2D_SpriteSheetFree(brand_sheet);
	C2D_TextBufDelete(tbuf);
	C3D_RenderTargetDelete(top_l);
	C3D_RenderTargetDelete(top_r);
	C3D_RenderTargetDelete(bottom);
	C2D_Fini();
	C3D_Fini();
	gfxExit();
}

void gfx_set_stereo(bool on)
{
	if (on == stereo) return;
	stereo = on;
	gfxSet3D(on);
}

bool gfx_stereo(void) { return stereo; }
float gfx_slider(void) { return osGet3DSliderState(); }

void gfx_frame_begin(void)
{
	C2D_TextBufClear(tbuf);
	C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
}

C3D_RenderTarget *gfx_top_target(int eye) { return eye ? top_r : top_l; }

static u32 to_rgba(u32 c2d)
{
	// C2D_Color32 es ABGR en memoria; C3D_RenderTargetClear espera RGBA
	return __builtin_bswap32(c2d);
}

void gfx_begin_top(int eye, u32 clear)
{
	C3D_RenderTarget *t = eye ? top_r : top_l;
	C3D_RenderTargetClear(t, C3D_CLEAR_ALL, to_rgba(clear), 0);
	C2D_SceneBegin(t);
}

void gfx_begin_bottom(u32 clear)
{
	C3D_RenderTargetClear(bottom, C3D_CLEAR_ALL, to_rgba(clear), 0);
	C2D_SceneBegin(bottom);
}

void gfx_frame_end(void)
{
	C3D_FrameEnd(0);
}

void gfx_rect(float x, float y, float w, float h, u32 c)
{
	C2D_DrawRectSolid(x, y, 0.5f, w, h, c);
}

void gfx_rect_grad(float x, float y, float w, float h, u32 top, u32 bot)
{
	C2D_DrawRectangle(x, y, 0.5f, w, h, top, top, bot, bot);
}

void gfx_frame(float x, float y, float w, float h, float t, u32 c)
{
	gfx_rect(x, y, w, t, c);
	gfx_rect(x, y + h - t, w, t, c);
	gfx_rect(x, y, t, h, c);
	gfx_rect(x + w - t, y, t, h, c);
}

void gfx_round_rect(float x, float y, float w, float h, float r, u32 c)
{
	if (r * 2 > h) r = h / 2;
	if (r * 2 > w) r = w / 2;
	gfx_rect(x + r, y, w - 2 * r, h, c);
	gfx_rect(x, y + r, r, h - 2 * r, c);
	gfx_rect(x + w - r, y + r, r, h - 2 * r, c);
	C2D_DrawCircleSolid(x + r, y + r, 0.5f, r, c);
	C2D_DrawCircleSolid(x + w - r, y + r, 0.5f, r, c);
	C2D_DrawCircleSolid(x + r, y + h - r, 0.5f, r, c);
	C2D_DrawCircleSolid(x + w - r, y + h - r, 0.5f, r, c);
}

void gfx_line(float x0, float y0, float x1, float y1, float thick, u32 c)
{
	C2D_DrawLine(x0, y0, c, x1, y1, c, thick, 0.5f);
}

void gfx_circle(float x, float y, float r, u32 c)
{
	C2D_DrawCircleSolid(x, y, 0.5f, r, c);
}

void gfx_tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 c)
{
	C2D_DrawTriangle(x0, y0, c, x1, y1, c, x2, y2, c, 0.5f);
}

void gfx_cut_rect(float x, float y, float w, float h, float cut, u32 c)
{
	if (cut > h) cut = h;
	if (cut > w) cut = w;
	if (cut <= 0) { gfx_rect(x, y, w, h, c); return; }
	gfx_rect(x, y, w, h - cut, c);
	gfx_rect(x, y + h - cut, w - cut, cut, c);
	gfx_tri(x + w - cut, y + h - cut, x + w, y + h - cut, x + w - cut, y + h, c);
}

void gfx_cut_frame(float x, float y, float w, float h, float cut, float t, u32 c)
{
	if (cut > h) cut = h;
	if (cut > w) cut = w;
	gfx_rect(x, y, w, t, c);                    // arriba
	gfx_rect(x, y, t, h, c);                    // izquierda
	gfx_rect(x, y + h - t, w - cut, t, c);      // abajo
	gfx_rect(x + w - t, y, t, h - cut, c);      // derecha
	// diagonal: paralelogramo de grosor t dentro del corte
	float ax = x + w - cut, ay = y + h, bx = x + w, by = y + h - cut;
	gfx_tri(ax - t, ay, bx, by - t, bx, by, c);
	gfx_tri(ax - t, ay, ax, ay, bx, by, c);
}

void gfx_slant_bar(float x, float y, float w, float h, u32 c)
{
	if (w <= h) { gfx_rect(x, y, w, h, c); return; }
	gfx_rect(x, y, w - h, h, c);
	gfx_tri(x + w - h, y, x + w, y, x + w - h, y + h, c);
}

// Símbolo Esmerodes: polígonos del SVG oficial (viewBox 87x116), triangulados.
void gfx_brand_symbol(float x, float y, float h, u32 c)
{
	static const float T[][6] = {
		// barra superior: (0,0) (78.14,0) (56.39,20) (0,20)
		{0, 0, 56.39f, 0, 0, 20}, {56.39f, 0, 56.39f, 20, 0, 20}, {56.39f, 0, 78.14f, 0, 56.39f, 20},
		// barra inferior: (0,96) (56.39,96) (78.14,116) (0,116)
		{0, 96, 56.39f, 96, 0, 116}, {56.39f, 96, 56.39f, 116, 0, 116}, {56.39f, 96, 78.14f, 116, 56.39f, 116},
		// brazo superior del "<": (87,0) (87,27.17) (53.47,58) (23.93,58)
		{87, 0, 87, 27.17f, 53.47f, 58}, {87, 0, 53.47f, 58, 23.93f, 58},
		// brazo inferior: (23.93,58) (53.47,58) (87,88.83) (87,116)
		{23.93f, 58, 53.47f, 58, 87, 88.83f}, {23.93f, 58, 87, 88.83f, 87, 116},
	};
	float s = h / 116.0f;
	for (size_t i = 0; i < sizeof T / sizeof T[0]; i++)
		gfx_tri(x + T[i][0] * s, y + T[i][1] * s, x + T[i][2] * s, y + T[i][3] * s,
		        x + T[i][4] * s, y + T[i][5] * s, c);
}

float gfx_brand_symbol_width(float h) { return h * 87.0f / 116.0f; }

void gfx_brand_wordmark(float cx, float cy, u32 c)
{
	if (!brand_sheet) return;
	C2D_Image img = C2D_SpriteSheetGetImage(brand_sheet, brand_wordmark_idx);
	C2D_ImageTint tint;
	C2D_PlainImageTint(&tint, c, 1.0f);   // color sólido; alfa = alfa de la textura x alfa de c
	float w = img.subtex->width, h = img.subtex->height;
	C2D_DrawImageAt(img, (float)(int)(cx - w / 2), (float)(int)(cy - h / 2), 0.5f, &tint, 1.0f, 1.0f);
}

float gfx_line_height(float size) { return 30.0f * size; }

float gfx_text_width(float size, const char *s)
{
	if (!s || !*s) return 0;
	C2D_Text t;
	C2D_TextParse(&t, tbuf, s);
	float w, h;
	C2D_TextGetDimensions(&t, size, size, &w, &h);
	return w;
}

float gfx_text(float x, float y, float size, u32 color, int align, const char *s)
{
	if (!s || !*s) return 0;
	C2D_Text t;
	C2D_TextParse(&t, tbuf, s);
	float w, h;
	C2D_TextGetDimensions(&t, size, size, &w, &h);
	if (align == AL_CENTER) x -= w / 2;
	else if (align == AL_RIGHT) x -= w;
	C2D_DrawText(&t, C2D_WithColor, x, y, 0.5f, size, size, color);
	return w;
}

float gfx_text_fit(float x, float y, float size, u32 color, int align, float maxw, const char *s)
{
	float w = gfx_text_width(size, s);
	if (w <= maxw) return gfx_text(x, y, size, color, align, s);
	// recorta por caracteres UTF-8 hasta que quepa con "..."
	char buf[300];
	size_t n = strlen(s);
	if (n > sizeof buf - 4) n = sizeof buf - 4;
	memcpy(buf, s, n);
	buf[n] = 0;
	while (n > 0) {
		do { n--; } while (n > 0 && ((unsigned char)buf[n] & 0xC0) == 0x80);
		buf[n] = 0;
		strcat(buf, "...");
		if (gfx_text_width(size, buf) <= maxw) break;
		buf[n] = 0;
	}
	return gfx_text(x, y, size, color, align, buf);
}

float gfx_text_wrap(float x, float y, float size, u32 color, float maxw, const char *s)
{
	if (!s || !*s) return 0;
	C2D_Text t;
	C2D_TextParse(&t, tbuf, s);
	float w, h;
	C2D_TextGetDimensions(&t, size, size, &w, &h);
	C2D_DrawText(&t, C2D_WithColor | C2D_WordWrap, x, y, 0.5f, size, size, color, maxw);
	// altura aproximada: líneas por ancho
	int lines = 1;
	for (const char *c = s; *c; c++) if (*c == '\n') lines++;
	float est = w / maxw;
	if (est > 1) lines += (int)est;
	return lines * gfx_line_height(size);
}
