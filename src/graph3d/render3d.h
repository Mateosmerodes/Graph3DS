// Render de superficies con citro3d (solo 3DS).
#ifndef G3_RENDER3D_H
#define G3_RENDER3D_H

#include "graph3d/surface.h"

typedef struct {
	float yaw, pitch, dist, panx, pany;
	float zscale;
} Camera3D;

bool r3d_init(void);
void r3d_exit(void);
// Copia la malla a memoria lineal (accesible por la GPU)
void r3d_upload(const SurfVertex *v, int nverts, const uint16_t *idx, int nidx, float zscale);
// Dibuja en el objetivo activo (llamar entre gfx_begin_top y el dibujo 2D)
void r3d_draw(const Camera3D *cam, float iod, bool have_mesh);
// Proyección por CPU de muchos vértices (render alternativo sin la GPU).
int r3d_project_many(const Camera3D *cam, const SurfVertex *v, int n, float *sx, float *sy, uint8_t *vis);
// Proyecta un punto de la caja normalizada a coordenadas de pantalla superior.
// Devuelve false si queda detrás de la cámara.
bool r3d_project(const Camera3D *cam, float x, float y, float z, float *sx, float *sy);

#endif
