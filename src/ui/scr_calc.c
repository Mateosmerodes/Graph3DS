// Modo calculadora: editor + teclado (inferior), historial y resultados (superior).
#include "ui/app.h"
#include "ui/theme.h"
#include "platform/gfx.h"
#include "core/format.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

#define APPROX "aprox."   // (≈ y ~ no existen en todas las fuentes)

static bool starts_binary_op(const char *s)
{
	static const char *ops[] = {"+", "\xC3\x97", "\xC3\xB7", "*", "/", "^", "\xC2\xB2", "!", "%", "^(-1)"};
	for (size_t i = 0; i < sizeof ops / sizeof ops[0]; i++)
		if (!strcmp(s, ops[i])) return true;
	return false;
}

static void run_silent(App *a, const char *src, CalcResult *r)
{
	calc_execute(src, &a->cfg.s, &a->st, app_scratch(), r);
}

static void memory_op(App *a, KeyAction act)
{
	CalcResult r;
	bool has_m = symtab_get_var(&a->st, "M") != NULL;
	if (act == KA_MC) {
		symtab_delete(&a->st, "M");
		app_toast(a, "Memoria borrada");
		app_symbols_changed(a);
		return;
	}
	if (!a->st.has_ans) { app_toast(a, "No hay resultado (Ans) que guardar"); return; }
	const char *src = act == KA_MS ? "M=Ans" : act == KA_MADD ? (has_m ? "M=M+Ans" : "M=Ans")
	                                                         : (has_m ? "M=M-Ans" : "M=-Ans");
	run_silent(a, src, &r);
	if (r.err) { app_toast(a, "Memoria: %s", r.msg); return; }
	char v[64];
	fmt_value(&r.v, &a->cfg.s, true, a->cfg.prefer_exact, v, sizeof v);
	app_toast(a, "M = %s", v);
	app_symbols_changed(a);
}

void calc_insert_key(App *a, Editor *ed, const KeyDef *k, bool in_session)
{
	switch (k->act) {
	case KA_INSERT:
		// operador al principio de una línea vacía: continúa desde Ans
		if (!in_session && ed->len == 0 && a->st.has_ans && starts_binary_op(k->ins)) ed_insert(ed, "Ans");
		if (!ed_insert(ed, k->ins)) app_toast(a, "Expresi\xC3\xB3n demasiado larga");
		break;
	case KA_DEL: ed_backspace(ed); break;
	case KA_AC: ed_clear(ed); break;
	case KA_LEFT: ed_left(ed); break;
	case KA_RIGHT: ed_right(ed); break;
	case KA_MR: ed_insert(ed, "M"); break;
	case KA_MS: case KA_MADD: case KA_MSUB: case KA_MC:
		if (in_session) app_toast(a, "Memoria: \xC3\xBAsala desde la calculadora");
		else memory_op(a, (KeyAction)k->act);
		break;
	default: break;
	}
}

// vista previa sin efectos secundarios (no asigna, no cambia Ans)
void calc_eval_preview(App *a, const char *src, char *out, size_t n, bool *err)
{
	out[0] = 0;
	*err = false;
	Arena *ar = app_scratch();
	ParseEnv env = {0};
	env.is_known = symtab_is_known;
	env.ud = &a->st;
	Stmt st;
	ParseResult pr;
	if (!parse_stmt(src, &env, ar, &st, &pr)) return;   // incompleta: sin vista previa
	if (st.kind == ST_ASSIGN) { snprintf(out, n, "asignar\xC3\xA1 %s", st.name); return; }
	if (st.kind == ST_FUNCDEF) { snprintf(out, n, "definir\xC3\xA1 %s(...)", st.name); return; }
	if (st.kind == ST_EQUATION) { snprintf(out, n, "ecuaci\xC3\xB3n: usa el modo Ecuaciones"); return; }
	EvalCtx c;
	eval_init(&c, &a->cfg.s, &a->st, ar);
	c.max_steps = 40000;       // la vista previa debe ser instantánea
	Value v = eval_node(&c, st.lhs);
	if (c.err) {
		if (c.err == E_LIMIT) return;
		*err = true;
		snprintf(out, n, "%s", c.msg[0] ? c.msg : g3_err_name(c.err));
		return;
	}
	char buf[96];
	bool exact = value_is_exact(&v) && !c.used_numeric;
	fmt_value(&v, &a->cfg.s, true, a->cfg.prefer_exact, buf, sizeof buf);
	snprintf(out, n, "%s %s", exact ? "=" : APPROX, buf);
}

static void execute(App *a)
{
	Editor *ed = &a->calc.ed;
	if (ed->len == 0) {
		const HistEntry *last = hist_get(&a->hist, a->hist.count - 1);
		if (!last) { app_toast(a, "Escribe una expresi\xC3\xB3n"); return; }
		ed_set(ed, last->expr);   // EXE con la línea vacía repite la última operación
	}
	CalcResult r;
	run_silent(a, ed->buf, &r);
	char res[192] = "", approx[48] = "", note[64] = "";
	bool exact = false;
	if (r.err) {
		snprintf(res, sizeof res, "%s", r.msg[0] ? r.msg : g3_err_name(r.err));
		if (r.numeric && r.num.method) snprintf(note, sizeof note, "M\xC3\xA9todo: %s", r.num.method);
	} else if (r.kind == ST_FUNCDEF) {
		snprintf(res, sizeof res, "%s", r.msg);
		exact = true;
		app_symbols_changed(a);
	} else {
		char v[160];
		exact = r.exact;
		if (r.v.kind == VAL_TEXT) {
			snprintf(v, sizeof v, "%s", r.v.text);
			exact = true;
		} else {
			fmt_value(&r.v, &a->cfg.s, true, true, v, sizeof v);
			// la aproximación decimal acompaña a los exactos no enteros
			if (exact && r.v.kind == VAL_NUM && !num_is_int(&r.v.n, NULL))
				fmt_num(&r.v.n, &a->cfg.s, true, false, approx, sizeof approx);
			if (exact && r.v.kind == VAL_MAT) {
				bool all_int = true;
				for (int i = 0; i < r.v.m->rows * r.v.m->cols; i++)
					if (!num_is_int(&r.v.m->e[i], NULL)) all_int = false;
				if (!all_int) fmt_value(&r.v, &a->cfg.s, true, false, approx, sizeof approx);
			}
		}
		if (r.kind == ST_ASSIGN) {
			snprintf(res, sizeof res, "%s = %s", r.name, v);
			app_symbols_changed(a);
		} else snprintf(res, sizeof res, "%s", v);
		if (r.numeric && r.num.method) {
			char e[24];
			fmt_double(r.num.error, 2, e, sizeof e);
			snprintf(note, sizeof note, "%s, error est. %s", r.num.method, e);
		}
	}
	hist_add(&a->hist, ed->buf, res, approx, a->cfg.s.angle, exact, r.err != E_OK, a->cfg.prefer_exact ? 0 : 1);
	hist_set_note(&a->hist, note);
	app_mark_dirty(a);
	ed_clear(ed);
	a->calc.recall = -1;
	a->calc.preview[0] = 0;
	a->calc.preview_src[0] = 0;
}

void calc_update(App *a, const Input *in)
{
	CalcState *c = &a->calc;
	const KeyDef *k = kb_update(&a->kb, in, true);
	if (k) {
		if (k->act == KA_EXE) execute(a);
		else calc_insert_key(a, &c->ed, k, false);
	}
	if (in->down & KEY_X) execute(a);
	if (in->rep & KEY_B) ed_backspace(&c->ed);
	if (in->down & KEY_SELECT) {
		a->cfg.prefer_exact = !a->cfg.prefer_exact;
		app_toast(a, a->cfg.prefer_exact ? "Resultados: forma exacta" : "Resultados: decimal");
		app_mark_dirty(a);
	}
	// Circle Pad: izquierda/derecha mueve el cursor; arriba/abajo recupera el historial
	if (c->recall_cool > 0) c->recall_cool--;
	if (in->cx < -90 && (a->frame % 4) == 0) ed_left(&c->ed);
	if (in->cx > 90 && (a->frame % 4) == 0) ed_right(&c->ed);
	if (c->recall_cool == 0 && (in->cy > 100 || in->cy < -100) && a->hist.count > 0) {
		int n = a->hist.count;
		if (in->cy > 100) c->recall = c->recall < 0 ? n - 1 : (c->recall > 0 ? c->recall - 1 : 0);
		else c->recall = c->recall < 0 ? -1 : (c->recall < n - 1 ? c->recall + 1 : -1);
		const HistEntry *e = c->recall >= 0 ? hist_get(&a->hist, c->recall) : NULL;
		ed_set(&c->ed, e ? e->expr : "");
		c->recall_cool = 12;
	}
	// toque en el editor: cursor al final
	if (touch_in(in, 0, 22, BOT_W, 44)) ed_end(&c->ed);
	// vista previa (solo cuando cambia el texto)
	if (strcmp(c->preview_src, c->ed.buf) != 0) {
		g3_strlcpy(c->preview_src, c->ed.buf, sizeof c->preview_src);
		if (c->ed.len) calc_eval_preview(a, c->ed.buf, c->preview, sizeof c->preview, &c->preview_err);
		else c->preview[0] = 0;
	}
}

static void calc_draw_history(App *a);

void calc_draw_top(App *a)
{
	calc_draw_history(a);
	// la barra de estado se dibuja al final: tapa las entradas que suben por arriba
	draw_status_bar(a, "Calculadora");
}

static void calc_draw_history(App *a)
{
	float bottom = SCR_H - 4;
	// línea actual con vista previa
	CalcState *c = &a->calc;
	if (c->ed.len) {
		gfx_rect(0, SCR_H - 40, TOP_W, 40, COL_BG2);
		gfx_text_fit(8, SCR_H - 38, TS_SMALL, COL_DIM, AL_LEFT, TOP_W - 16, c->ed.buf);
		if (c->preview[0])
			gfx_text_fit(TOP_W - 8, SCR_H - 23, TS_NORMAL, c->preview_err ? COL_ERROR : COL_ACCENT, AL_RIGHT,
			             TOP_W - 16, c->preview);
		bottom = SCR_H - 44;
	}
	float y = bottom;
	if (a->hist.count == 0) {
		gfx_text(TOP_W / 2, 70, TS_LARGE, COL_TEXT, AL_CENTER, "Graph3DS");
		gfx_text(TOP_W / 2, 98, TS_SMALL, COL_DIM, AL_CENTER, "Escribe una expresi\xC3\xB3n con el teclado t\xC3\xA1" "ctil");
		gfx_text(TOP_W / 2, 114, TS_SMALL, COL_DIM, AL_CENTER, "y pulsa EXE o el bot\xC3\xB3n X.  START: men\xC3\xBA y ayuda");
		gfx_text(TOP_W / 2, 140, TS_SMALL, COL_FAINT, AL_CENTER, "Ejemplos:  sqrt(8)   sin(pi/3)   f(x)=x^2+1   [1,2;3,4]^-1");
		return;
	}
	for (int i = a->hist.count - 1; i >= 0 && y > 24; i--) {
		const HistEntry *e = hist_get(&a->hist, i);
		bool show_dec = !a->cfg.prefer_exact && e->approx[0];
		const char *main = show_dec ? e->approx : e->result;
		bool approx_mark = !e->is_error && (!e->exact || show_dec);
		bool second = !e->is_error && a->cfg.prefer_exact && e->approx[0];
		float h = 13 + 20 + (second ? 13 : 0) + (e->note[0] ? 12 : 0) + 6;
		float top = y - h;
		if (i == c->recall) gfx_rect(0, top, TOP_W, h, COL_PANEL);
		gfx_text_fit(8, top + 2, TS_SMALL, COL_DIM, AL_LEFT, TOP_W - 16, e->expr);
		char line[220];
		snprintf(line, sizeof line, "%s%s", approx_mark ? APPROX " " : "", main);
		gfx_text_fit(TOP_W - 8, top + 14, TS_LARGE, e->is_error ? COL_ERROR : COL_TEXT, AL_RIGHT, TOP_W - 16, line);
		float yy = top + 34;
		if (second) {
			snprintf(line, sizeof line, APPROX " %s", e->approx);
			gfx_text_fit(TOP_W - 8, yy, TS_SMALL, COL_ACCENT, AL_RIGHT, TOP_W - 16, line);
			yy += 13;
		}
		if (e->note[0]) gfx_text_fit(TOP_W - 8, yy, 0.36f, COL_FAINT, AL_RIGHT, TOP_W - 16, e->note);
		if (e->angle == ANG_DEG && !e->is_error) gfx_text(8, top + 14, 0.32f, COL_FAINT, AL_LEFT, "DEG");
		gfx_rect(8, y - 2, TOP_W - 16, 1, COL_GRID);
		y = top;
	}
}

void calc_draw_bottom(App *a)
{
	draw_tabs(a);
	char title[64];
	snprintf(title, sizeof title, "Expresi\xC3\xB3n   [teclado: %s]", kb_page_name(a->kb.page));
	draw_editor_box(&a->calc.ed, 22, 44, title, true);
	kb_draw(&a->kb);
	draw_hints("A:tecla B:borrar X:calcular Y:p\xC3\xA1gina SEL:exacto/dec L/R:modo");
}
