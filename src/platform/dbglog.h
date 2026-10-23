// Registro de diagnóstico en la SD (sdmc:/3ds/Graph3DS/debug.log).
// Cada línea se escribe y el archivo se cierra enseguida: si la consola se
// cuelga o salta una excepción, la última línea indica el último paso completado.
#ifndef G3_DBGLOG_H
#define G3_DBGLOG_H

void dbg_open(const char *path);          // vacía el archivo al arrancar
void dbg_log(const char *fmt, ...) __attribute__((format(printf, 1, 2)));
// limita el registro a las primeras 'n' líneas (para no castigar la SD)
void dbg_budget(int n);

#endif
