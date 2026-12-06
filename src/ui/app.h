// Estado global de la aplicación y contrato entre las pantallas.
#ifndef G3_APP_H
#define G3_APP_H

#include "core/eval.h"
#include "core/fexpr.h"
#include "math/equation.h"
#include "math/area.h"
#include "graph2d/plot2d.h"
#include "graph3d/surface.h"
#include "storage/history.h"
#include "storage/persist.h"
#include "ui/editor.h"
#include "ui/keyboard.h"
#include "platform/input.h"

// MODE_HOME va al final del enum (no cambia los valores anteriores) pero es la primera pestaña
typedef enum { MODE_CALC, MODE_GRAPH2D, MODE_GRAPH3D, MODE_EQUATION, MODE_MATRIX, MODE_HOME, MODE_COUNT } Mode;
typedef enum { OV_NONE, OV_MENU, OV_HISTORY, OV_VARS, OV_SETTINGS, OV_HELP } Overlay;

struct App;
typedef void (*EditDone)(struct App *a, const char *text, int tag);

// Sesión de edición compartida: el editor + teclado de la pantalla inferior
// se usa para cualquier campo (funciones, superficie, celdas de matriz...).
typedef struct {
	bool active;
	char title[48];
	char help[80];
	Editor ed;
	EditDone done;     // se llama al aceptar (no al cancelar)
	int tag;
	bool scalar_hint;  // muestra la vista previa numérica
} EditSession;

typedef struct {
	Editor ed;
	int recall;               // índice de historial recuperado con el Circle Pad (-1 ninguno)
	int scroll;               // desplazamiento del historial en la pantalla superior
	char preview[96];         // vista previa del resultado mientras se escribe
	bool preview_err;
	char preview_src[G3_EXPR_MAX + 1];
	int recall_cool;
} CalcState;

typedef struct {
	FxProg prog[GRAPH_SLOTS];
	G3Err err[GRAPH_SLOTS];
	char msg[GRAPH_SLOTS][64];
	bool compiled;            // programas al día
	bool dirty;               // trazos que recalcular
	int sel;                  // función seleccionada
	double cur_x;             // cursor de trazado (coordenada x)
	bool cursor_on;
	u64 last_us;              // tiempo del último muestreo (medido)
	long last_evals;
	// área entre la función seleccionada (f) y otra función o el eje x (g)
	bool area_on;             // panel de área activo
	int area_g;               // índice de g (-1 = eje x)
	double area_a, area_b;    // límites de integración
	int area_pick;            // límite que fija A en el cursor (0 = a, 1 = b)
	bool area_dirty;          // recalcular la integral
	bool vis_dirty;           // recalcular intersecciones visibles y sombreado
	G3Err area_err;
	AreaResult area;
	int nix;                  // intersecciones de f y g en la vista
	double ix[AREA_MAX_X];
} Graph2DState;

typedef struct {
	G3Err err;                // primer error de los objetos activos
	char msg[80];
	int sel;                  // objeto seleccionado en el panel (0..OBJ3D_MAX-1)
	int nsurf, ncurve;        // objetos dibujables (activos y sin error)
	bool colormap;            // una sola superficie: color por altura y barra de color
	int comp_i;               // superficie que se está calculando
	int surf_done;            // superficies ya calculadas
	int tris_total;           // triángulos de la escena completa
	int dropped;              // triángulos omitidos (huecos/saltos)
	int breaks;               // cortes en curvas (no definidas o saltos)
	bool curve_clipped;       // curvas con valores extremos fuera de la caja
	bool compiled;
	bool computing;
	bool mesh_ready;
	bool need_upload;
	float yaw, pitch, dist, panx, pany;
	SurfMeshInfo info;
	u64 t_start, compute_us;
	int built_n;
	// escena y calidad adaptativa
	int range_full, range_lod;   // rangos del búfer de la GPU (-1 si no hay)
	int lod_step;                // paso de la malla reducida (1 = sin reducción)
	bool preview;                // mostrando la vista previa de baja resolución
	bool over_budget;            // la malla completa superó el presupuesto de GPU
	bool using_lod;              // último fotograma dibujado con la malla reducida
	int moving;                  // fotogramas restantes de "cámara en movimiento"
	float gpu_ms, gpu_full_ms;   // tiempo de GPU (media) total y con malla completa
	float zlo, zhi;              // rango mostrado (copia para la barra de color)
	int undefined;
	bool range_clipped;
	bool scene_full;             // no cupo en el búfer de la GPU
} Graph3DState;

#define SYS_MAX 4
typedef struct {
	char text[G3_EXPR_MAX + 1];
	char var[G3_NAME_MAX];
	EqSolution sol;
	bool has_sol;
	G3Err err;
	char msg[96];
	bool system;              // modo sistema lineal
	int n;                    // incógnitas del sistema (2..4)
	char cell[SYS_MAX][SYS_MAX + 1][40];
	int sr, sc;               // celda seleccionada
	Num sys_x[SYS_MAX];
	bool sys_ok;
	char sys_msg[96];
	int sel;                  // fila de la interfaz seleccionada (modo ecuación)
} EqState;

#define MAT_NAMES 6             // matrices con nombre A..F
#define MAT_UI_MAX 6            // tamaño máximo en el editor
#define MAT_CELL 48             // texto de una celda / resultado
typedef struct {
	int cur;                  // matriz en edición (0=A .. 5=F)
	int other;                // segundo operando de las operaciones binarias
	int sr, sc;               // celda seleccionada
	char title[64];
	bool has_res;
	bool res_err;
	char res_msg[96];
	int res_kind;             // 0 escalar, 1 matriz, 2 valores propios
	int rr, rc;
	char res_cell[MAT_UI_MAX * MAT_UI_MAX + 2][MAT_CELL];   // resultado como texto
	char res_scalar[160];
	bool exact;
	int op_sel;               // botón de operación con foco
	int eig_scroll;
} MatState;

typedef struct {
	int cat;                  // categoría con el foco (0..CAT_N-1)
	bool in_list;             // mostrando las opciones de la categoría
	int item, scroll;         // opción con el foco y desplazamiento de la lista
} HomeState;

typedef struct App {
	Mode mode;
	Overlay ov;
	AppConfig cfg;
	SymTable st;
	History hist;
	Keyboard kb;
	EditSession edit;
	CalcState calc;
	Graph2DState g2;
	Graph3DState g3;
	EqState eq;
	MatState mat;
	HomeState home;
	// listas (historial, variables, ajustes, ayuda, menú)
	int list_sel, list_scroll;
	int confirm;              // confirmación pendiente (pulsar dos veces)
	bool quit;
	char toast[96];
	int toast_t;
	u32 frame;
	bool save_pending;
	int save_timer;
	char data_dir[64];
	float fps;
	u64 frame_us;             // CPU del último fotograma (sin esperar vsync)
	float cpu_avg_ms;         // media móvil del tiempo de CPU por fotograma
	float cpu_max_ms;         // máximo reciente
	int splash;               // fotogramas restantes de la pantalla de arranque (0 = terminada)
} App;

// --- app.c ---
void app_init(App *a);
void app_update(App *a, const Input *in);
void app_draw(App *a);
void app_shutdown(App *a);
void app_toast(App *a, const char *fmt, ...);
void app_mark_dirty(App *a);           // guardar en breve
void app_save_now(App *a);
Arena *app_scratch(void);              // arena temporal reiniciada
void app_symbols_changed(App *a);      // variables/funciones cambiaron: recompilar gráficas
void edit_begin(App *a, const char *title, const char *text, EditDone done, int tag);
const char *mode_name(Mode m);
// barras comunes
void draw_status_bar(App *a, const char *title);
void draw_tabs(App *a);
void draw_hints(const char *hints);
void draw_editor_box(const Editor *ed, float y, float h, const char *title, bool focus);
bool button(const Input *in, float x, float y, float w, float h, const char *label, u32 bg, bool draw_only);
void draw_button(float x, float y, float w, float h, const char *label, u32 bg, u32 fg, bool focus);
bool touch_in(const Input *in, float x, float y, float w, float h);

// --- pantallas ---
void calc_update(App *a, const Input *in);
void calc_draw_top(App *a);
void calc_draw_bottom(App *a);
void calc_insert_key(App *a, Editor *ed, const KeyDef *k, bool in_session);
void calc_eval_preview(App *a, const char *src, char *out, size_t n, bool *err);

void g2_update(App *a, const Input *in);
void g2_draw_top(App *a);
void g2_draw_bottom(App *a);
void g2_invalidate(App *a);

void g3_update(App *a, const Input *in);
void g3_draw_top(App *a, int eye, float iod);
void g3_draw_bottom(App *a);
void g3_invalidate(App *a);
void g3_render_init(void);
void g3_render_exit(void);

void eq_update(App *a, const Input *in);
void eq_draw_top(App *a);
void eq_draw_bottom(App *a);

void mat_update(App *a, const Input *in);
void mat_draw_top(App *a);
void mat_draw_bottom(App *a);
void mat_enter(App *a);

void home_update(App *a, const Input *in);
void home_draw_top(App *a);
void home_draw_bottom(App *a);

// pantalla de arranque con la marca (scr_splash.c)
#define SPLASH_FRAMES 110
void splash_update(App *a, const Input *in);
void splash_draw_top(App *a);
void splash_draw_bottom(App *a);

// accesos desde la pantalla de inicio
void app_set_mode(App *a, Mode m);
void app_open_overlay(App *a, Overlay o);
void eq_preset(App *a, const char *text);   // ecuación escrita y resuelta
void g2_area_open(App *a);                   // gráfica 2D con el panel de área

void ov_update(App *a, const Input *in);
void ov_draw_top(App *a);
void ov_draw_bottom(App *a);

#endif
