// Graph3DS - punto de entrada y bucle principal (Nintendo 3DS).
#include <3ds.h>
#include "platform/gfx.h"
#include "platform/input.h"
#include "ui/app.h"
#include "platform/dbglog.h"

// pila del hilo principal: el analizador y el evaluador son recursivos
u32 __stacksize__ = 256 * 1024;

static App app;   // estado grande: fuera de la pila

int main(void)
{
	gfx_init();
	app_init(&app);
	Input in = {0};
	while (aptMainLoop() && !app.quit) {
		u64 t0 = now_us();
		input_scan(&in);
		app_update(&app, &in);
		u64 t1 = now_us();
		gfx_frame_begin();                 // puede esperar a la sincronía vertical
		u64 t2 = now_us();
		app_draw(&app);
		// tiempo de CPU (lógica + preparación del dibujo), sin la espera de vsync
		app.frame_us = (t1 - t0) + (now_us() - t2);
		float ms = app.frame_us / 1000.0f;
		app.cpu_avg_ms = app.cpu_avg_ms * 0.95f + ms * 0.05f;
		app.cpu_max_ms = app.cpu_max_ms * 0.995f;
		if (ms > app.cpu_max_ms) app.cpu_max_ms = ms;
		gfx_frame_end();
		// diagnóstico: el fotograma se envió; si la GPU se cuelga, el siguiente no llega a empezar
		static int frames3d;
		if (app.mode == MODE_GRAPH3D && app.ov == OV_NONE && frames3d < 3) {
			frames3d++;
			dbg_log("fotograma 3D %d enviado (C3D_FrameEnd)", frames3d);
		}
	}
	app_shutdown(&app);
	gfx_exit();
	return 0;
}
