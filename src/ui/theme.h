// Paleta de la interfaz: identidad Esmerodes (negro, blanco y grises como estructura)
// con el acento propio de Graph3DS, el óxido (chapa metálica oxidada).
#ifndef G3_THEME_H
#define G3_THEME_H

#include <citro2d.h>

// formato de color de citro2d (ABGR); expresiones constantes
#define RGBA(r, g, b, a) ((u32)(((u32)(a) << 24) | ((u32)(b) << 16) | ((u32)(g) << 8) | (u32)(r)))
#define RGB(r, g, b) RGBA((r), (g), (b), 0xFF)

// estructura (Obsidian #090909, Off-white #F4F4F2, Graphite)
#define COL_BG        RGB(0x09, 0x09, 0x09)
#define COL_BG2       RGB(0x10, 0x10, 0x10)
#define COL_PANEL     RGB(0x17, 0x17, 0x17)
#define COL_PANEL2    RGB(0x20, 0x20, 0x20)
#define COL_PANEL3    RGB(0x2B, 0x2B, 0x2A)
#define COL_LINE      RGB(0x33, 0x33, 0x32)
#define COL_TEXT      RGB(0xF4, 0xF4, 0xF2)
#define COL_DIM       RGB(0x9C, 0x9C, 0x98)
#define COL_FAINT     RGB(0x63, 0x63, 0x60)
#define COL_ON_ACCENT RGB(0xF4, 0xF4, 0xF2)   // texto sobre el óxido (4.9:1)

// acento: óxido
#define COL_RUST      RGB(0xB4, 0x47, 0x2A)   // rellenos (EXE, pestaña activa, barras)
#define COL_RUST_HI   RGB(0xC6, 0x55, 0x33)   // brillo superior de la "chapa"
#define COL_ACCENT    RGB(0xE0, 0x70, 0x45)   // texto y líneas sobre fondo oscuro (6:1)
#define COL_ACCENT_D  RGB(0x4A, 0x1E, 0x12)   // óxido profundo: fondos teñidos, barras de desplazamiento
#define COL_ACCENT2   COL_ACCENT              // segundo nivel de énfasis (antes naranja)

// estados (distintos del óxido en tono para no confundir acento con error)
#define COL_ERROR     RGB(0xFF, 0x4F, 0x7B)
#define COL_OK        RGB(0x7B, 0xD8, 0x8F)
#define COL_WARN      RGB(0xF2, 0xC1, 0x4E)

// gráficas
#define COL_GRID      RGB(0x15, 0x15, 0x15)
#define COL_GRID2     RGB(0x1F, 0x1F, 0x1F)
#define COL_AXIS      RGB(0x8A, 0x8A, 0x86)
#define COL_SHADOW    RGBA(0x00, 0x00, 0x00, 0x90)
#define COL_OVERLAY   RGBA(0x09, 0x09, 0x09, 0xE0) // paneles flotantes sobre gráficas

// teclas
#define KEY_NUM_BG    RGB(0x26, 0x26, 0x25)
#define KEY_OP_BG     RGB(0x30, 0x30, 0x2F)
#define KEY_FN_BG     RGB(0x1C, 0x1C, 0x1C)
#define KEY_CTL_BG    RGB(0x15, 0x15, 0x15)
#define KEY_DEL_BG    RGB(0x4A, 0x1E, 0x12)
#define KEY_EXE_BG    COL_RUST
#define KEY_FOCUS     COL_TEXT

// esquina cortada estándar (lenguaje geométrico del símbolo)
#define CUT_S 3.0f
#define CUT_M 6.0f
#define CUT_L 10.0f

static const u32 GRAPH_COLORS[8] = {
	RGB(0xE0, 0x70, 0x45), RGB(0x4F, 0xC3, 0xF7), RGB(0x81, 0xC7, 0x84), RGB(0xF0, 0x62, 0x92),
	RGB(0xF2, 0xC1, 0x4E), RGB(0xBA, 0x68, 0xC8), RGB(0xE0, 0xE0, 0xDC), RGB(0x4D, 0xB6, 0xAC),
};
static const char *const GRAPH_COLOR_NAMES[8] = {
	"\xC3\xB3" "xido", "cian", "verde", "rosa", "amarillo", "violeta", "blanco", "turquesa",
};

#endif
