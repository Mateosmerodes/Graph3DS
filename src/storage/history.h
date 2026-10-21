// Historial de operaciones: búfer circular de tamaño fijo (sin asignaciones).
#ifndef G3_HISTORY_H
#define G3_HISTORY_H

#include "core/g3.h"

#define HIST_MAX 60

typedef struct {
	uint32_t seq;            // número de operación (creciente)
	uint8_t angle;           // AngleMode usado
	uint8_t exact;           // resultado exacto
	uint8_t is_error;        // la operación produjo un error
	uint8_t fmt;             // 0 = exacto preferido, 1 = decimal
	char expr[G3_EXPR_MAX + 1];
	char result[192];        // texto del resultado (o mensaje de error)
	char approx[48];         // aproximación decimal (vacío si no aplica)
	char note[64];           // método/precisión de resultados numéricos
} HistEntry;

typedef struct {
	HistEntry e[HIST_MAX];
	int start, count;
	uint32_t next_seq;
	bool dirty;
} History;

void hist_init(History *h);
void hist_add(History *h, const char *expr, const char *result, const char *approx,
              AngleMode angle, bool exact, bool is_error, int fmt);
void hist_set_note(History *h, const char *note);   // nota de la última entrada
// i = 0 es la entrada más antigua, count-1 la más reciente
const HistEntry *hist_get(const History *h, int i);
bool hist_delete(History *h, int i);
void hist_clear(History *h);
bool hist_save(const History *h, const char *path);
bool hist_load(History *h, const char *path);

#endif
