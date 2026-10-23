// Persistencia de definiciones (variables y funciones) y configuración.
// Formatos de texto sencillos, documentados en docs/FORMATOS.md.
#ifndef G3_PERSIST_H
#define G3_PERSIST_H

#include "core/eval.h"
#include "graph2d/plot2d.h"
#include "graph3d/surface.h"

#define GRAPH_SLOTS 6

typedef struct {
	char expr[G3_EXPR_MAX + 1];
	bool enabled;
	uint8_t color;     // índice de la paleta
	uint8_t style;     // 0 línea, 1 gruesa, 2 puntos
} GraphSlot;

typedef struct {
	G3Settings s;
	bool prefer_exact;          // mostrar forma exacta cuando exista
	GraphSlot slots[GRAPH_SLOTS];
	View2D view;
	char surf_expr[G3_EXPR_MAX + 1];
	SurfDomain dom;
	int mesh_n;
	bool stereo;
	bool render_cpu;            // 3D dibujado por la CPU (malla de alambre) en vez de la GPU
	bool debug_log;             // registro de diagnóstico en debug.log (clave "debug=1")
	int quality;                // calidad 3D: 0 auto, 1 alta (siempre completa), 2 rápida (siempre reducida)
	float zscale;
	int eq_lo, eq_hi;           // intervalo de búsqueda de raíces
} AppConfig;

void config_default(AppConfig *c);
bool config_save(const AppConfig *c, const char *path);
bool config_load(AppConfig *c, const char *path);     // las claves desconocidas se ignoran

// Texto analizable de un valor (persistencia exacta)
void value_store_string(const Value *v, char *buf, size_t n);

// defs.txt: una definición por línea ("a = 3/4", "f(x) = sin(x)")
bool defs_save(const SymTable *st, const char *path);
// Carga las definiciones; devuelve el número de líneas con error (se ignoran).
int defs_load(SymTable *st, const G3Settings *s, const char *path, int *loaded);

#endif
