// Entrada: botones con autorrepetición, pantalla táctil y Circle Pad.
#ifndef G3_INPUT_H
#define G3_INPUT_H

#include <3ds.h>
#include <stdbool.h>

typedef struct {
	u32 down, held, up;
	u32 rep;              // down + autorrepetición (cruceta, A, B)
	bool t_down, t_held, t_up;
	int tx, ty;           // posición táctil actual (o la última)
	int tx0, ty0;         // posición donde empezó el toque
	int tdx, tdy;         // desplazamiento desde el fotograma anterior
	int cx, cy;           // Circle Pad (-156..156), con zona muerta aplicada
	u32 frames_held_touch;
} Input;

void input_scan(Input *in);

#endif
