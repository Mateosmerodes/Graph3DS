#include "platform/input.h"
#include <string.h>

#define REPEAT_KEYS (KEY_DUP | KEY_DDOWN | KEY_DLEFT | KEY_DRIGHT | KEY_B | KEY_A)
#define REPEAT_DELAY 18   // fotogramas antes de repetir
#define REPEAT_RATE 4

void input_scan(Input *in)
{
	static int held_frames[32];
	hidScanInput();
	in->down = hidKeysDown();
	in->held = hidKeysHeld();
	in->up = hidKeysUp();
	in->rep = in->down;
	for (int b = 0; b < 32; b++) {
		u32 m = 1u << b;
		if (!(REPEAT_KEYS & m)) continue;
		if (in->held & m) {
			held_frames[b]++;
			if (held_frames[b] > REPEAT_DELAY && (held_frames[b] - REPEAT_DELAY) % REPEAT_RATE == 0) in->rep |= m;
		} else held_frames[b] = 0;
	}
	bool was = in->t_held;
	in->t_held = (in->held & KEY_TOUCH) != 0;
	in->t_down = in->t_held && !was;
	in->t_up = !in->t_held && was;
	in->tdx = in->tdy = 0;
	if (in->t_held) {
		touchPosition tp;
		hidTouchRead(&tp);
		if (in->t_down) { in->tx0 = tp.px; in->ty0 = tp.py; in->frames_held_touch = 0; }
		else { in->tdx = tp.px - in->tx; in->tdy = tp.py - in->ty; in->frames_held_touch++; }
		in->tx = tp.px;
		in->ty = tp.py;
	}
	circlePosition cp;
	hidCircleRead(&cp);
	in->cx = (cp.dx > 18 || cp.dx < -18) ? cp.dx : 0;
	in->cy = (cp.dy > 18 || cp.dy < -18) ? cp.dy : 0;
}
