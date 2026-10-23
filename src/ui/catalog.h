// Catálogo de la pantalla de inicio por categorías (estilo calculadora Casio).
// Solo datos: la pantalla (scr_home.c) ejecuta las acciones. Independiente de la
// consola para poder comprobar en el PC que todas las plantillas son válidas.
#ifndef G3_CATALOG_H
#define G3_CATALOG_H

#include <stdbool.h>
#include <stdint.h>

typedef enum {
	CAT_NONE,
	CAT_GO_CALC, CAT_GO_2D, CAT_GO_3D, CAT_GO_EQ, CAT_GO_MAT,   // abrir un modo
	CAT_GO_AREA,                                               // 2D con el panel de área
	CAT_OV_VARS, CAT_OV_HISTORY, CAT_OV_SETTINGS, CAT_OV_HELP, // listas
	CAT_CALC_TMPL,     // calculadora con la plantilla escrita (EXE la calcula)
	CAT_EQ_TMPL,       // ecuaciones con la plantilla resuelta
} CatAction;

typedef struct {
	const char *label;
	const char *desc;      // explicación breve (pantalla superior)
	uint8_t act;           // CatAction
	const char *tmpl;      // plantilla de ejemplo (CAT_*_TMPL)
	bool complex;          // necesita el modo complejo
} CatItem;

typedef struct {
	const char *name;
	const char *icon;      // texto del icono
	const char *desc;
	uint8_t act;           // acción directa (si no hay elementos)
	const CatItem *items;
	int nitems;
} Category;

#define CAT_N 9
extern const Category CATEGORIES[CAT_N];

#endif
