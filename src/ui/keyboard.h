// Teclado científico táctil con páginas y foco navegable con la cruceta.
#ifndef G3_KEYBOARD_H
#define G3_KEYBOARD_H

#include "platform/input.h"

typedef enum {
	KA_NONE, KA_INSERT, KA_DEL, KA_AC, KA_LEFT, KA_RIGHT, KA_EXE, KA_PAGE,
	KA_MS, KA_MR, KA_MADD, KA_MSUB, KA_MC,
} KeyAction;

enum { KS_NUM, KS_OP, KS_FN, KS_CTL, KS_DEL, KS_EXE };

typedef struct {
	const char *label;
	const char *ins;     // texto a insertar (KA_INSERT)
	uint8_t act;
	uint8_t style;
} KeyDef;

#define KB_COLS 6
#define KB_ROWS 5
#define KB_PAGES 4

typedef struct {
	int page;
	int fx, fy;          // tecla con foco (cruceta)
	int flash;           // realce breve de la tecla pulsada
	int flash_i;
	float y0, h;         // zona de pantalla
	bool show_focus;
} Keyboard;

void kb_init(Keyboard *k, float y0, float h);
// Procesa toque, cruceta+A e Y (página). Devuelve la tecla activada o NULL.
const KeyDef *kb_update(Keyboard *k, const Input *in, bool use_dpad);
void kb_draw(const Keyboard *k);
const char *kb_page_name(int page);

#endif
