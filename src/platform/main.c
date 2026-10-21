// Graph3DS - punto de entrada y bucle principal (Nintendo 3DS).
#include <3ds.h>
#include "platform/gfx.h"
#include "platform/input.h"
#include "ui/app.h"

// pila del hilo principal: el analizador y el evaluador son recursivos
u32 __stacksize__ = 256 * 1024;

static App app;   // estado grande: fuera de la pila

int main(void)
{
	gfx_init();
	app_init(&app);
	Input in = {0};
	while (aptMainLoop() && !app.quit) {
		u64 t0 = osGetTime();
		input_scan(&in);
		app_update(&app, &in);
		gfx_frame_begin();
		app_draw(&app);
		app.frame_ms = osGetTime() - t0;   // CPU de actualización + envío de órdenes
		gfx_frame_end();
	}
	app_shutdown(&app);
	gfx_exit();
	return 0;
}
