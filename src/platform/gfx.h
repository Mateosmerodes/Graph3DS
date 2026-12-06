// Capa gráfica de la plataforma (citro2d/citro3d). Solo para la 3DS.
#ifndef G3_GFX_H
#define G3_GFX_H

#include <3ds.h>
#include <citro2d.h>
#include <stdbool.h>

// tiempo en microsegundos (contador de ciclos del ARM11)
static inline u64 now_us(void) { return (u64)(svcGetSystemTick() / CPU_TICKS_PER_USEC); }

#define TOP_W 400
#define BOT_W 320
#define SCR_H 240

enum { AL_LEFT = 0, AL_CENTER = 1, AL_RIGHT = 2 };

// tamaños de texto (escala de la fuente del sistema)
#define TS_SMALL  0.40f
#define TS_NORMAL 0.50f
#define TS_LARGE  0.62f
#define TS_HUGE   0.80f

void gfx_init(void);
void gfx_exit(void);
void gfx_set_stereo(bool on);        // activa el 3D estereoscópico (solo modo 3D)
bool gfx_stereo(void);
float gfx_slider(void);              // posición del deslizador 3D (0..1)

void gfx_frame_begin(void);
// eye: 0 izquierdo, 1 derecho. Prepara el objetivo superior para dibujar en 2D.
void gfx_begin_top(int eye, u32 clear);
void gfx_begin_bottom(u32 clear);
C3D_RenderTarget *gfx_top_target(int eye);
void gfx_frame_end(void);

void gfx_rect(float x, float y, float w, float h, u32 c);
void gfx_rect_grad(float x, float y, float w, float h, u32 top, u32 bottom);
void gfx_frame(float x, float y, float w, float h, float t, u32 c);
void gfx_round_rect(float x, float y, float w, float h, float r, u32 c);
void gfx_line(float x0, float y0, float x1, float y1, float thick, u32 c);
void gfx_circle(float x, float y, float r, u32 c);
void gfx_tri(float x0, float y0, float x1, float y1, float x2, float y2, u32 c);

// Rectángulo con la esquina inferior derecha cortada en diagonal (lenguaje del símbolo).
void gfx_cut_rect(float x, float y, float w, float h, float cut, u32 c);
void gfx_cut_frame(float x, float y, float w, float h, float cut, float t, u32 c);
// Barra con el extremo derecho en diagonal (subrayados, indicadores).
void gfx_slant_bar(float x, float y, float w, float h, u32 c);

// Marca Esmerodes. El símbolo se dibuja en vectores con la geometría del SVG oficial
// (87x116); (x, y) es la esquina superior izquierda y h la altura.
void gfx_brand_symbol(float x, float y, float h, u32 c);
float gfx_brand_symbol_width(float h);
// Logotipo "Esmerodes" (textura del PNG oficial, 260x35 px) centrado en (cx, cy).
void gfx_brand_wordmark(float cx, float cy, u32 c);

// Texto UTF-8 (fuente del sistema). Devuelve el ancho dibujado.
float gfx_text(float x, float y, float size, u32 color, int align, const char *s);
float gfx_text_width(float size, const char *s);
// Texto recortado a maxw (añade "..." si no cabe). Devuelve el ancho.
float gfx_text_fit(float x, float y, float size, u32 color, int align, float maxw, const char *s);
// Texto multilínea con ajuste de palabras; devuelve la altura usada.
float gfx_text_wrap(float x, float y, float size, u32 color, float maxw, const char *s);
float gfx_line_height(float size);

#endif
