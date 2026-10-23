// Render 3D con citro3d (solo 3DS).
//
// Escena = UN búfer de vértices en memoria lineal, configurado una sola vez por
// fotograma y dibujado con C3D_DrawArrays por rangos:
//   [ ejes | rango 0 | rango 1 | ... ]
// Cada objeto aporta uno o varios rangos (p. ej. malla completa y malla reducida).
// No se usa C3D_DrawElements ni se cambia de búfer a mitad de fotograma: esa
// combinación colgaba la GPU de una Old 3DS real (en el emulador funcionaba).
#ifndef G3_RENDER3D_H
#define G3_RENDER3D_H

#include "graph3d/surface.h"

#define R3D_MAX_RANGES 16
#define R3D_SCENE_VERTS 72000      // capacidad del búfer (≈1.7 MB)

typedef struct {
	float yaw, pitch, dist, panx, pany;
	float zscale;
} Camera3D;

bool r3d_init(void);
void r3d_exit(void);

// Vacía la escena (los ejes se conservan).
void r3d_scene_clear(void);
// Añade una malla indexada expandiéndola a triángulos. Devuelve el id del rango o
// -1 si no cabe en el búfer.
int r3d_scene_add_indexed(const SurfVertex *v, int nverts, const uint16_t *idx, int nidx);
// Añade triángulos ya expandidos (n múltiplo de 3). Devuelve el id o -1.
int r3d_scene_add_tris(const SurfVertex *tris, int n);
// Vuelca la caché de datos tras añadir rangos (llamar una vez al terminar).
void r3d_scene_commit(void);
int r3d_range_verts(int id);
int r3d_scene_used(void);          // vértices usados (sin ejes)

// Dibuja los ejes y los rangos indicados en el objetivo activo.
void r3d_draw(const Camera3D *cam, float iod, const int *ranges, int nranges);
// Tiempo de GPU del último fotograma (ms) según citro3d.
float r3d_gpu_ms(void);

// Proyección por CPU de muchos vértices (render alternativo sin la GPU).
int r3d_project_many(const Camera3D *cam, const SurfVertex *v, int n, float *sx, float *sy, uint8_t *vis);
// Proyecta un punto de la caja normalizada a coordenadas de pantalla superior.
// Devuelve false si queda detrás de la cámara.
bool r3d_project(const Camera3D *cam, float x, float y, float z, float *sx, float *sy);

#endif
