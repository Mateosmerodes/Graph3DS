// Pantallas superpuestas: menú (START), historial, variables, ajustes y ayuda.
#include "ui/app.h"
#include "ui/theme.h"
#include "platform/gfx.h"
#include "core/format.h"
#include "storage/persist.h"
#include <stdio.h>
#include <string.h>

#ifndef G3_VERSION
#define G3_VERSION "dev"
#endif

#define ROW_H 30
#define LIST_Y 24
#define LIST_ROWS 6

// ------------------------------------------------------------------ menú

static const char *const MENU[] = {
	"Volver", "Historial", "Variables y funciones", "Ajustes", "Ayuda y controles",
	"Guardar ahora", "Salir de Graph3DS",
};
#define MENU_N 7

// ------------------------------------------------------------------ ayuda

static const char *const HELP_TITLES[] = {
	"Controles generales", "Calculadora", "Gr\xC3\xA1" "fica 2D", "Gr\xC3\xA1" "fica 3D", "Ecuaciones",
	"Matrices", "Sintaxis", "Funciones",
};
static const char *const HELP_TEXT[] = {
	"L / R: modo anterior / siguiente (o toca las pesta\xC3\xB1" "as).\n"
	"START: este men\xC3\xBA (historial, variables, ajustes, ayuda, salir).\n"
	"La pantalla t\xC3\xA1" "ctil y los botones funcionan a la vez.\n"
	"En cualquier campo de texto: A pulsa la tecla con foco, B borra\n"
	"(con el campo vac\xC3\xADo cancela), X acepta, SELECT cancela,\n"
	"Y cambia de p\xC3\xA1gina del teclado y el Circle Pad mueve el cursor.\n"
	"Los datos se guardan solos en sdmc:/3ds/Graph3DS/.",

	"Cruceta: mover el foco del teclado.  A: pulsar la tecla.\n"
	"B: borrar.  X o EXE: calcular.  Y: p\xC3\xA1gina del teclado.\n"
	"SELECT: mostrar resultados exactos o decimales.\n"
	"Circle Pad arriba/abajo: recuperar operaciones anteriores.\n"
	"EXE con la l\xC3\xADnea vac\xC3\xAD" "a repite la \xC3\xBAltima operaci\xC3\xB3n.\n"
	"Un operador al empezar contin\xC3\xBA" "a desde Ans (p.ej. \"+2\").\n"
	"Memoria: MS guarda Ans en M, M+ / M- suman/restan Ans,\n"
	"MR inserta M y MC la borra.  Definir: a=2, f(x)=x^2+a.",

	"Arriba: el plano.  Abajo: Y1..Y6 (toca el color para cambiarlo,\n"
	"la casilla para activarla, el texto para editar y el estilo\n"
	"para alternar fina/gruesa/puntos).\n"
	"Circle Pad: desplazar.  Cruceta izq/der: mover el cursor de\n"
	"trazado; arriba/abajo: funci\xC3\xB3n seleccionada.\n"
	"X / Y: acercar / alejar.  A: editar.  B: activar/desactivar.\n"
	"SELECT: vista inicial.  \"Ajustar Y\" encuadra la funci\xC3\xB3n y\n"
	"\"x = ...\" eval\xC3\xBA" "a en un punto. Se cortan las as\xC3\xADntotas y saltos.",

	"Superficie z = f(x,y) con la GPU (citro3d).\n"
	"Circle Pad o arrastrar en la zona t\xC3\xA1" "ctil: girar.\n"
	"Cruceta: desplazar.  X / Y: acercar / alejar.\n"
	"A: editar la expresi\xC3\xB3n.  B: cancelar un c\xC3\xA1lculo largo.\n"
	"SELECT: c\xC3\xA1mara inicial.  Malla de 8x8 a 64x64.\n"
	"Colores: azul z<0, blanco z=0, rojo z>0 (si el rango cruza 0).\n"
	"Los puntos no definidos y los saltos dejan huecos.\n"
	"Est\xC3\xA9reo: act\xC3\xADvalo y usa el deslizador 3D.",

	"Escribe una ecuaci\xC3\xB3n (p.ej. x^2-5x+6=0) y pulsa X.\n"
	"Grado 1 y 2: soluci\xC3\xB3n exacta, incluidas ra\xC3\xAD" "ces complejas.\n"
	"Otras ecuaciones: b\xC3\xBAsqueda num\xC3\xA9rica en el intervalo\n"
	"indicado (bisecci\xC3\xB3n + Newton), con su residuo.\n"
	"Las soluciones se marcan como exactas o aproximadas.\n"
	"SELECT: sistema lineal n x n (2 a 4 inc\xC3\xB3gnitas): edita los\n"
	"coeficientes con la cruceta y A; X resuelve con fracciones.",

	"Edita A, B y C (Y cambia de matriz). Cruceta: celda.\n"
	"A: editar la celda (admite expresiones: 1/3, sqrt(2), pi).\n"
	"B: poner la celda a 0.  X: determinante.  SELECT: inversa.\n"
	"Botones: det, inv, trans, rref, rango, A+B, A-B, AxB,\n"
	"cuadrado y resoluci\xC3\xB3n A x = B.  Tama\xC3\xB1o m\xC3\xA1ximo 8x8.\n"
	"En la calculadora: [1,2;3,4], det(A), A*B, inv(A), A^-1,\n"
	"dot(u,v), cross(u,v), norm(v), linsolve(A,b), ident(3).",

	"Precedencia: ^ > -unario > * / impl\xC3\xAD" "cita > + -.\n"
	"-2^2 = -4.  2^3^2 = 2^9.  1/2x = (1/2)x.  2^-1 = 0.5.\n"
	"Multiplicaci\xC3\xB3n impl\xC3\xAD" "cita: 2x, 3(4+1), (a)(b), 2sin(x), xy.\n"
	"x% = x/100.  30\xC2\xB0 = grados.  1.5E-3 notaci\xC3\xB3n cient\xC3\xAD" "fica.\n"
	"log = decimal, ln = natural, log(x,b) en base b.\n"
	"Exactos: fracciones, ra\xC3\xAD" "ces (2\xE2\x88\x9A" "2) y \xCF\x80. \"aprox.\" indica aproximaci\xC3\xB3n.\n"
	"i = unidad imaginaria (activa los complejos en Ajustes).",

	"sin cos tan sec csc cot asin acos atan atan2 sinh cosh tanh\n"
	"asinh acosh atanh ln log exp sqrt cbrt root(x,n) abs round\n"
	"floor ceil sign fact gamma mod gcd lcm nCr nPr min max rad deg\n"
	"re im conj arg polar(r,a)  det inv trans ident dot cross norm\n"
	"linsolve rref rank trace zeros  approx frac\n"
	"deriv(f,x,x0)  integ(f,x,a,b)  sum(f,k,a,b)  prod(f,k,a,b)\n"
	"solve(f,x,x0) Newton  bisect(f,x,a,b)  diff(f,x) simb\xC3\xB3lica",
};
#define HELP_N 8

// ------------------------------------------------------------------ ajustes

#define SET_N 13
#define SET_CLEAR 11   // primera entrada que pide confirmación (A dos veces)
static const char *const SET_NAMES[SET_N] = {
	"Unidad angular", "N\xC3\xBAmeros complejos", "Formato complejo", "Resultado preferido",
	"Cifras significativas", "Tolerancia num\xC3\xA9rica", "Iteraciones m\xC3\xA1ximas", "Malla 3D",
	"Estereoscop\xC3\xAD" "a 3D", "Dibujo 3D", "Calidad 3D", "Borrar variables y funciones", "Restablecer ajustes",
};
static const char *const SET_HELP[SET_N] = {
	"Radianes o grados para sin, cos, tan y sus inversas.",
	"Desactivados: sqrt(-1) es un error de dominio. Activados: 0+1i.",
	"Rectangular a+bi o polar r\xE2\x88\xA0" "\xCE\xB8 (\xCE\xB8 en la unidad angular).",
	"Formas exactas (fracciones, \xE2\x88\x9A, \xCF\x80) o decimales. Tambi\xC3\xA9n con SELECT.",
	"N\xC3\xBAmero de cifras significativas en los decimales mostrados.",
	"Tolerancia de Newton, bisecci\xC3\xB3n y cuadratura.",
	"L\xC3\xADmite de iteraciones de los m\xC3\xA9todos iterativos.",
	"Puntos por lado de la superficie 3D (m\xC3\xA1s = m\xC3\xA1s detalle y m\xC3\xA1s lento).",
	"Efecto 3D del modo gr\xC3\xA1" "fica 3D (usa el deslizador de la consola).",
	"GPU: superficie s\xC3\xB3lida con citro3d. CPU: malla de alambre sin la GPU (alternativa segura).",
	"Auto: malla reducida al mover la c\xC3\xA1mara o si la GPU no llega. Alta: siempre completa. R\xC3\xA1pida: siempre reducida.",
	"Elimina todas las definiciones del usuario. Pulsa A dos veces.",
	"Vuelve a los ajustes de f\xC3\xA1" "brica. Pulsa A dos veces.",
};
static const double TOLS[] = {1e-6, 1e-8, 1e-10, 1e-12, 1e-14};

static void set_value_text(App *a, int i, char *b, size_t n)
{
	G3Settings *s = &a->cfg.s;
	switch (i) {
	case 0: snprintf(b, n, "%s", s->angle == ANG_DEG ? "Grados (DEG)" : "Radianes (RAD)"); break;
	case 1: snprintf(b, n, "%s", s->complex_mode ? "Activados" : "Desactivados"); break;
	case 2: snprintf(b, n, "%s", s->cfmt == CPLX_POLAR ? "Polar" : s->cfmt == CPLX_AUTO ? "Auto (según entrada)" : "Rectangular"); break;
	case 3: snprintf(b, n, "%s", a->cfg.prefer_exact ? "Exacto" : "Decimal"); break;
	case 4: snprintf(b, n, "%d", s->digits); break;
	case 5: snprintf(b, n, "%g", s->tol); break;
	case 6: snprintf(b, n, "%d", s->max_iter); break;
	case 7: snprintf(b, n, "%dx%d", a->cfg.mesh_n, a->cfg.mesh_n); break;
	case 8: snprintf(b, n, "%s", a->cfg.stereo ? "S\xC3\xAD" : "No"); break;
	case 9: snprintf(b, n, "%s", a->cfg.render_cpu ? "CPU (alambre)" : "GPU (s\xC3\xB3lido)"); break;
	case 10: snprintf(b, n, "%s", a->cfg.quality == 1 ? "Alta" : a->cfg.quality == 2 ? "R\xC3\xA1pida" : "Auto"); break;
	default: snprintf(b, n, "%s", a->confirm == i + 1 ? "\xC2\xBF" "Seguro? A otra vez" : "A"); break;
	}
}

static void settings_changed(App *a)
{
	g2_invalidate(a);
	g3_invalidate(a);
	a->calc.preview_src[0] = 1;   // fuerza a recalcular la vista previa
	a->calc.preview_src[1] = 0;
	app_mark_dirty(a);
}

static void set_change(App *a, int i, int dir)
{
	G3Settings *s = &a->cfg.s;
	switch (i) {
	case 0: s->angle = s->angle == ANG_DEG ? ANG_RAD : ANG_DEG; break;
	case 1: s->complex_mode = !s->complex_mode; break;
	case 2: s->cfmt = (ComplexFormat)((s->cfmt + (dir < 0 ? 2 : 1)) % 3); break;
	case 3: a->cfg.prefer_exact = !a->cfg.prefer_exact; break;
	case 4: s->digits += dir; if (s->digits < 4) s->digits = 4; if (s->digits > 15) s->digits = 15; break;
	case 5: {
		int k = 0;
		for (int j = 0; j < 5; j++) if (s->tol >= TOLS[j] * 0.99) k = j;
		k += dir;
		if (k < 0) k = 0;
		if (k > 4) k = 4;
		s->tol = TOLS[k];
		break;
	}
	case 6: s->max_iter += dir * 20; if (s->max_iter < 20) s->max_iter = 20; if (s->max_iter > 500) s->max_iter = 500; break;
	case 7: a->cfg.mesh_n += dir * 8; if (a->cfg.mesh_n < SURF_MIN_N) a->cfg.mesh_n = SURF_MIN_N; if (a->cfg.mesh_n > SURF_MAX_N) a->cfg.mesh_n = SURF_MAX_N; break;
	case 8: a->cfg.stereo = !a->cfg.stereo; break;
	case 9: a->cfg.render_cpu = !a->cfg.render_cpu; break;
	case 10: a->cfg.quality = (a->cfg.quality + (dir < 0 ? 2 : 1)) % 3; break;
	case 11:
		if (a->confirm == i + 1) {
			symtab_clear(&a->st);
			a->confirm = 0;
			app_toast(a, "Variables y funciones borradas");
			app_symbols_changed(a);
		} else a->confirm = i + 1;
		return;
	case 12:
		if (a->confirm == i + 1) {
			AppConfig d;
			config_default(&d);
			a->cfg.s = d.s;
			a->cfg.prefer_exact = d.prefer_exact;
			a->cfg.mesh_n = d.mesh_n;
			a->cfg.stereo = d.stereo;
			a->cfg.stereo_depth = d.stereo_depth;
			a->cfg.render_cpu = d.render_cpu;
			a->cfg.quality = d.quality;
			a->confirm = 0;
			app_toast(a, "Ajustes restablecidos");
		} else a->confirm = i + 1;
		break;
	}
	settings_changed(a);
}

// ------------------------------------------------------------------ variables

typedef struct { bool func; int idx; } VarRef;

static int list_vars(App *a, VarRef *out, int max)
{
	int n = 0;
	for (int i = 0; i < G3_MAX_VARS && n < max; i++)
		if (a->st.vars[i].used) { out[n].func = false; out[n].idx = i; n++; }
	for (int i = 0; i < G3_MAX_FUNCS && n < max; i++)
		if (a->st.funcs[i].used) { out[n].func = true; out[n].idx = i; n++; }
	return n;
}

static void var_line(App *a, VarRef r, char *b, size_t n, bool pretty)
{
	if (r.func) {
		const UFunc *f = &a->st.funcs[r.idx];
		size_t L = (size_t)snprintf(b, n, "%s(", f->name);
		for (int p = 0; p < f->np && L < n; p++) L += (size_t)snprintf(b + L, n - L, "%s%s", p ? "," : "", f->params[p]);
		const char *body = f->body_src;
		while (*body == ' ') body++;
		if (L < n) snprintf(b + L, n - L, ") = %s", body);
	} else {
		const UVar *v = &a->st.vars[r.idx];
		char val[200];
		if (pretty) fmt_value(&v->v, &a->cfg.s, true, a->cfg.prefer_exact, val, sizeof val);
		else value_store_string(&v->v, val, sizeof val);
		snprintf(b, n, "%s = %s", v->name, val);
	}
}

// ------------------------------------------------------------------ comunes

static int list_count(App *a)
{
	VarRef tmp[G3_MAX_VARS + G3_MAX_FUNCS];
	switch (a->ov) {
	case OV_MENU: return MENU_N;
	case OV_HISTORY: return a->hist.count;
	case OV_VARS: return list_vars(a, tmp, G3_MAX_VARS + G3_MAX_FUNCS);
	case OV_SETTINGS: return SET_N;
	case OV_HELP: return HELP_N;
	default: return 0;
	}
}

static void open_ov(App *a, Overlay o)
{
	a->ov = o;
	a->list_sel = 0;
	a->list_scroll = 0;
	a->confirm = 0;
}

static void to_calc(App *a, const char *text)
{
	ed_set(&a->calc.ed, text);
	a->mode = MODE_CALC;
	a->ov = OV_NONE;
}

static void activate(App *a, int i)
{
	switch (a->ov) {
	case OV_MENU:
		switch (i) {
		case 0: a->ov = OV_NONE; break;
		case 1: open_ov(a, OV_HISTORY); a->list_sel = a->hist.count ? a->hist.count - 1 : 0; break;
		case 2: open_ov(a, OV_VARS); break;
		case 3: open_ov(a, OV_SETTINGS); break;
		case 4: open_ov(a, OV_HELP); break;
		case 5: app_save_now(a); break;
		case 6: a->quit = true; break;
		}
		break;
	case OV_HISTORY: {
		const HistEntry *e = hist_get(&a->hist, i);
		if (e) to_calc(a, e->expr);
		break;
	}
	case OV_VARS: {
		VarRef refs[G3_MAX_VARS + G3_MAX_FUNCS];
		int n = list_vars(a, refs, G3_MAX_VARS + G3_MAX_FUNCS);
		if (i < n) {
			char b[G3_EXPR_MAX + 1];
			var_line(a, refs[i], b, sizeof b, false);
			to_calc(a, b);
		}
		break;
	}
	case OV_SETTINGS: set_change(a, i, 1); break;
	default: break;
	}
}

void ov_update(App *a, const Input *in)
{
	int n = list_count(a);
	if (in->down & (KEY_B | KEY_START)) {
		if (a->ov == OV_MENU || (in->down & KEY_START)) a->ov = OV_NONE;
		else open_ov(a, OV_MENU);
		return;
	}
	if (a->ov == OV_HELP) {
		if (in->rep & (KEY_DUP | KEY_L)) a->list_sel = (a->list_sel + HELP_N - 1) % HELP_N;
		if (in->rep & (KEY_DDOWN | KEY_R)) a->list_sel = (a->list_sel + 1) % HELP_N;
		if (in->t_down && in->ty >= LIST_Y && in->ty < 220) {
			int i = (in->ty - LIST_Y) / 24;
			if (i >= 0 && i < HELP_N) a->list_sel = i;
		}
		return;
	}
	if (n > 0) {
		if (in->rep & KEY_DUP) { a->list_sel = (a->list_sel + n - 1) % n; a->confirm = 0; }
		if (in->rep & KEY_DDOWN) { a->list_sel = (a->list_sel + 1) % n; a->confirm = 0; }
		if (a->list_sel >= n) a->list_sel = n - 1;
	}
	if (a->ov == OV_SETTINGS) {
		if (in->rep & KEY_DLEFT) set_change(a, a->list_sel, -1);
		if (in->rep & KEY_DRIGHT) set_change(a, a->list_sel, 1);
	}
	if ((in->down & KEY_A) && n > 0) activate(a, a->list_sel);
	if (a->ov == OV_HISTORY && n > 0) {
		const HistEntry *e = hist_get(&a->hist, a->list_sel);
		if ((in->down & KEY_X) && e && !e->is_error) {
			// reutiliza el resultado (sin el prefijo "nombre = " de las asignaciones)
			const char *r = e->result;
			const char *eq = strstr(r, " = ");
			if (eq) r = eq + 3;
			to_calc(a, r);
			return;
		}
		if (in->down & KEY_Y) { hist_delete(&a->hist, a->list_sel); app_mark_dirty(a); }
		if (in->down & KEY_SELECT) {
			if (a->confirm == 99) { hist_clear(&a->hist); a->confirm = 0; app_mark_dirty(a); app_toast(a, "Historial borrado"); }
			else { a->confirm = 99; app_toast(a, "Pulsa SELECT otra vez para borrar todo"); }
		}
	}
	if (a->ov == OV_VARS && n > 0) {
		VarRef refs[G3_MAX_VARS + G3_MAX_FUNCS];
		list_vars(a, refs, G3_MAX_VARS + G3_MAX_FUNCS);
		VarRef r = refs[a->list_sel];
		const char *name = r.func ? a->st.funcs[r.idx].name : a->st.vars[r.idx].name;
		if (in->down & KEY_Y) {
			if (a->confirm == 50) {
				char nm[G3_NAME_MAX];
				g3_strlcpy(nm, name, sizeof nm);
				symtab_delete(&a->st, nm);
				a->confirm = 0;
				app_toast(a, "'%s' eliminada", nm);
				app_symbols_changed(a);
			} else { a->confirm = 50; app_toast(a, "Pulsa Y otra vez para eliminar '%s'", name); }
		}
		if (in->down & KEY_X) {
			char ins[G3_NAME_MAX + 2];
			snprintf(ins, sizeof ins, "%s%s", name, r.func ? "(" : "");
			ed_insert(&a->calc.ed, ins);
			a->mode = MODE_CALC;
			a->ov = OV_NONE;
			return;
		}
	}
	n = list_count(a);
	// scroll para mantener visible la selección
	if (a->list_sel < a->list_scroll) a->list_scroll = a->list_sel;
	if (a->list_sel >= a->list_scroll + LIST_ROWS) a->list_scroll = a->list_sel - LIST_ROWS + 1;
	// táctil
	if (in->t_down && in->ty >= LIST_Y && in->ty < LIST_Y + LIST_ROWS * ROW_H) {
		int i = a->list_scroll + (in->ty - LIST_Y) / ROW_H;
		if (i < n) {
			if (i == a->list_sel || a->ov == OV_MENU) activate(a, i);
			a->list_sel = i;
		}
	}
	if (touch_in(in, 0, 0, BOT_W, LIST_Y)) {
		if (a->ov == OV_MENU) a->ov = OV_NONE;
		else open_ov(a, OV_MENU);
	}
}

static const char *ov_title(App *a)
{
	switch (a->ov) {
	case OV_MENU: return "Men\xC3\xBA";
	case OV_HISTORY: return "Historial";
	case OV_VARS: return "Variables y funciones";
	case OV_SETTINGS: return "Ajustes";
	case OV_HELP: return "Ayuda";
	default: return "";
	}
}

void ov_draw_bottom(App *a)
{
	gfx_rect(0, 0, BOT_W, LIST_Y - 2, COL_PANEL);
	gfx_text(8, 3, TS_NORMAL, COL_ACCENT, AL_LEFT, ov_title(a));
	gfx_text(BOT_W - 8, 5, TS_SMALL, COL_DIM, AL_RIGHT, a->ov == OV_MENU ? "B: cerrar" : "B: volver");
	int n = list_count(a);
	char b[300];
	if (a->ov == OV_HELP) {
		for (int i = 0; i < HELP_N; i++) {
			float y = LIST_Y + i * 24;
			gfx_rect(0, y, BOT_W, 22, i == a->list_sel ? COL_PANEL3 : COL_PANEL);
			if (i == a->list_sel) gfx_rect(0, y, 3, 22, COL_ACCENT);
			gfx_text(10, y + 3, TS_NORMAL, COL_TEXT, AL_LEFT, HELP_TITLES[i]);
		}
		draw_hints("Cruceta o L/R: tema   B: volver   START: cerrar");
		return;
	}
	if (n == 0) gfx_text(BOT_W / 2, 100, TS_NORMAL, COL_DIM, AL_CENTER, a->ov == OV_HISTORY ? "El historial est\xC3\xA1 vac\xC3\xADo" : "No hay definiciones");
	VarRef refs[G3_MAX_VARS + G3_MAX_FUNCS];
	if (a->ov == OV_VARS) list_vars(a, refs, G3_MAX_VARS + G3_MAX_FUNCS);
	for (int k = 0; k < LIST_ROWS; k++) {
		int i = a->list_scroll + k;
		if (i >= n) break;
		float y = LIST_Y + k * ROW_H;
		bool sel = i == a->list_sel;
		gfx_rect(0, y, BOT_W, ROW_H - 2, sel ? COL_PANEL3 : COL_PANEL);
		if (sel) gfx_rect(0, y, 3, ROW_H - 2, COL_ACCENT);
		switch (a->ov) {
		case OV_MENU:
			gfx_text(12, y + 6, TS_NORMAL, i == MENU_N - 1 ? COL_ACCENT2 : COL_TEXT, AL_LEFT, MENU[i]);
			break;
		case OV_HISTORY: {
			const HistEntry *e = hist_get(&a->hist, i);
			gfx_text_fit(8, y + 1, 0.38f, COL_DIM, AL_LEFT, BOT_W - 16, e->expr);
			snprintf(b, sizeof b, "%s%s", e->is_error ? "" : (e->exact ? "= " : "aprox. "), e->result);
			gfx_text_fit(BOT_W - 8, y + 13, 0.44f, e->is_error ? COL_ERROR : COL_TEXT, AL_RIGHT, BOT_W - 16, b);
			break;
		}
		case OV_VARS:
			var_line(a, refs[i], b, sizeof b, true);
			gfx_text_fit(10, y + 7, TS_SMALL, refs[i].func ? COL_ACCENT2 : COL_TEXT, AL_LEFT, BOT_W - 20, b);
			break;
		case OV_SETTINGS:
			gfx_text(10, y + 7, TS_SMALL, COL_TEXT, AL_LEFT, SET_NAMES[i]);
			set_value_text(a, i, b, sizeof b);
			gfx_text(BOT_W - 10, y + 7, TS_SMALL, i >= SET_CLEAR ? COL_ACCENT2 : COL_ACCENT, AL_RIGHT, b);
			break;
		default: break;
		}
	}
	if (n > LIST_ROWS) {   // barra de desplazamiento
		float h = LIST_ROWS * ROW_H, bh = h * LIST_ROWS / n;
		gfx_rect(BOT_W - 3, LIST_Y + h * a->list_scroll / n, 3, bh, COL_DIM);
	}
	switch (a->ov) {
	case OV_MENU: draw_hints("Cruceta: elegir   A: abrir   B o START: cerrar"); break;
	case OV_HISTORY: draw_hints("A:reusar expr. X:reusar resultado Y:borrar SEL(x2):borrar todo"); break;
	case OV_VARS: draw_hints("A: editar en la calculadora   X: insertar   Y (x2): eliminar"); break;
	case OV_SETTINGS: draw_hints("Cruceta arriba/abajo: elegir   izq/der o A: cambiar   B: volver"); break;
	default: break;
	}
}

void ov_draw_top(App *a)
{
	draw_status_bar(a, ov_title(a));
	char b[400];
	switch (a->ov) {
	case OV_MENU:
		gfx_text(TOP_W / 2, 46, TS_HUGE, COL_TEXT, AL_CENTER, "Graph3DS");
		gfx_slant_bar(TOP_W / 2 - 30, 74, 60, 3, COL_RUST);
		snprintf(b, sizeof b, "Calculadora cient\xC3\xAD" "fica gr\xC3\xA1" "fica  -  versi\xC3\xB3n %s", G3_VERSION);
		gfx_text(TOP_W / 2, 84, TS_SMALL, COL_DIM, AL_CENTER, b);
		snprintf(b, sizeof b, "Historial: %d / %d   Variables: %d   Funciones: %d", a->hist.count, HIST_MAX,
		         symtab_count_vars(&a->st), symtab_count_funcs(&a->st));
		gfx_text(TOP_W / 2, 120, TS_SMALL, COL_TEXT, AL_CENTER, b);
		snprintf(b, sizeof b, "Datos: %s", a->data_dir);
		gfx_text(TOP_W / 2, 136, TS_SMALL, COL_DIM, AL_CENTER, b);
		snprintf(b, sizeof b, "Memoria libre (heap lineal): %lu KB", (unsigned long)(linearSpaceFree() / 1024));
		gfx_text(TOP_W / 2, 152, TS_SMALL, COL_DIM, AL_CENTER, b);
		snprintf(b, sizeof b, "CPU por fotograma: %.2f ms (media), %.2f ms (m\xC3\xA1x.)", a->cpu_avg_ms, a->cpu_max_ms);
		gfx_text(TOP_W / 2, 168, TS_SMALL, COL_DIM, AL_CENTER, b);
		gfx_brand_symbol(TOP_W / 2 - gfx_brand_symbol_width(16) / 2, 186, 16, COL_DIM);
		gfx_text(TOP_W / 2, 210, 0.36f, COL_FAINT, AL_CENTER, "Homebrew no oficial. Licencia MIT. Hecho con devkitPro/libctru/citro2d/citro3d.");
		break;
	case OV_HISTORY: {
		const HistEntry *e = hist_get(&a->hist, a->list_sel);
		if (!e) break;
		snprintf(b, sizeof b, "Operaci\xC3\xB3n n.\xC2\xBA %lu   %s   %s", (unsigned long)e->seq, e->angle == ANG_DEG ? "grados" : "radianes",
		         e->is_error ? "error" : (e->exact ? "exacto" : "aproximado"));
		gfx_text(10, 26, TS_SMALL, COL_DIM, AL_LEFT, b);
		gfx_text_wrap(10, 46, TS_NORMAL, COL_TEXT, TOP_W - 20, e->expr);
		gfx_text_wrap(10, 110, TS_LARGE, e->is_error ? COL_ERROR : COL_ACCENT, TOP_W - 20, e->result);
		if (e->approx[0]) { snprintf(b, sizeof b, "aprox. %s", e->approx); gfx_text_wrap(10, 170, TS_NORMAL, COL_TEXT, TOP_W - 20, b); }
		if (e->note[0]) gfx_text_wrap(10, 200, TS_SMALL, COL_DIM, TOP_W - 20, e->note);
		break;
	}
	case OV_VARS: {
		VarRef refs[G3_MAX_VARS + G3_MAX_FUNCS];
		int n = list_vars(a, refs, G3_MAX_VARS + G3_MAX_FUNCS);
		gfx_text(10, 26, TS_SMALL, COL_DIM, AL_LEFT, "Definiciones guardadas en defs.txt (una por l\xC3\xADnea).");
		if (a->list_sel < n) {
			var_line(a, refs[a->list_sel], b, sizeof b, true);
			gfx_text_wrap(10, 50, TS_LARGE, COL_TEXT, TOP_W - 20, b);
		}
		gfx_text(10, 200, TS_SMALL, COL_FAINT, AL_LEFT, "Nuevas definiciones: escribe a = 2 o f(x) = ... en la calculadora.");
		break;
	}
	case OV_SETTINGS:
		gfx_text(10, 30, TS_LARGE, COL_TEXT, AL_LEFT, SET_NAMES[a->list_sel]);
		gfx_text_wrap(10, 60, TS_NORMAL, COL_DIM, TOP_W - 20, SET_HELP[a->list_sel]);
		break;
	case OV_HELP:
		gfx_text(10, 22, TS_LARGE, COL_ACCENT, AL_LEFT, HELP_TITLES[a->list_sel]);
		{
			// texto línea a línea
			const char *t = HELP_TEXT[a->list_sel];
			float y = 48;
			char line[200];
			while (*t && y < SCR_H - 10) {
				const char *nl = strchr(t, '\n');
				size_t L = nl ? (size_t)(nl - t) : strlen(t);
				if (L >= sizeof line) L = sizeof line - 1;
				memcpy(line, t, L);
				line[L] = 0;
				gfx_text(10, y, 0.44f, COL_TEXT, AL_LEFT, line);
				y += 17;
				t += L + (nl ? 1 : 0);
			}
		}
		break;
	default: break;
	}
}
