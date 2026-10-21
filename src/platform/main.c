// Graph3DS - prototipo nativo (Fase B)
#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>

int main(void)
{
	gfxInitDefault();
	C3D_Init(C3D_DEFAULT_CMDBUF_SIZE);
	C2D_Init(C2D_DEFAULT_MAX_OBJECTS);
	C2D_Prepare();

	C3D_RenderTarget *top = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
	C3D_RenderTarget *bot = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
	C2D_TextBuf tbuf = C2D_TextBufNew(1024);
	C2D_Text txt;
	char line[128];
	int tx = -1, ty = -1;
	u32 frames = 0;

	while (aptMainLoop()) {
		hidScanInput();
		u32 down = hidKeysDown(), held = hidKeysHeld();
		if (down & KEY_START) break;
		if (held & KEY_TOUCH) {
			touchPosition tp; hidTouchRead(&tp);
			tx = tp.px; ty = tp.py;
		}
		frames++;

		C2D_TextBufClear(tbuf);
		C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
		C2D_TargetClear(top, C2D_Color32(0x14, 0x18, 0x24, 0xFF));
		C2D_SceneBegin(top);
		snprintf(line, sizeof line, "Graph3DS prototipo\nframes=%lu  keys=%08lX\nSTART: salir",
			(unsigned long)frames, (unsigned long)held);
		C2D_TextParse(&txt, tbuf, line);
		C2D_DrawText(&txt, C2D_WithColor, 10, 10, 0, 0.7f, 0.7f, C2D_Color32(0xE0, 0xE8, 0xFF, 0xFF));

		C2D_TargetClear(bot, C2D_Color32(0x20, 0x24, 0x30, 0xFF));
		C2D_SceneBegin(bot);
		snprintf(line, sizeof line, "tactil: %d,%d", tx, ty);
		C2D_TextParse(&txt, tbuf, line);
		C2D_DrawText(&txt, C2D_WithColor, 10, 10, 0, 0.6f, 0.6f, C2D_Color32(0xFF, 0xFF, 0xFF, 0xFF));
		if (tx >= 0) C2D_DrawCircleSolid(tx, ty, 0, 6, C2D_Color32(0xFF, 0x80, 0x40, 0xFF));
		C3D_FrameEnd(0);
	}

	C2D_TextBufDelete(tbuf);
	C2D_Fini();
	C3D_Fini();
	gfxExit();
	return 0;
}
