#include "ui/keyboard.h"
#include "ui/theme.h"
#include "platform/gfx.h"
#include <string.h>

#define I(l, s) {l, s, KA_INSERT, KS_NUM}
#define O(l, s) {l, s, KA_INSERT, KS_OP}
#define F(l, s) {l, s, KA_INSERT, KS_FN}

// fila inferior común a todas las páginas
#define BOTTOM_ROW \
	{"P\xC3\xA1g", NULL, KA_PAGE, KS_CTL}, {"\xE2\x86\x90", NULL, KA_LEFT, KS_CTL}, \
	{"\xE2\x86\x92", NULL, KA_RIGHT, KS_CTL}, {"DEL", NULL, KA_DEL, KS_DEL}, \
	O("=", "="), {"EXE", NULL, KA_EXE, KS_EXE}

static const KeyDef pages[KB_PAGES][KB_ROWS][KB_COLS] = {
	{ // 0: números y operadores
		{I("7", "7"), I("8", "8"), I("9", "9"), O("(", "("), O(")", ")"), {"AC", NULL, KA_AC, KS_DEL}},
		{I("4", "4"), I("5", "5"), I("6", "6"), O("\xC3\x97", "\xC3\x97"), O("\xC3\xB7", "\xC3\xB7"), F("\xE2\x88\x9A", "\xE2\x88\x9A(")},
		{I("1", "1"), I("2", "2"), I("3", "3"), O("+", "+"), O("-", "-"), O("^", "^")},
		{I("0", "0"), I(".", "."), O("E", "E"), O(",", ","), F("x", "x"), F("Ans", "Ans")},
		{BOTTOM_ROW},
	},
	{ // 1: funciones científicas
		{F("sin", "sin("), F("cos", "cos("), F("tan", "tan("), F("ln", "ln("), F("log", "log("), F("e^x", "e^(")},
		{F("asin", "asin("), F("acos", "acos("), F("atan", "atan("), F("x\xC2\xB2", "\xC2\xB2"), F("x^-1", "^(-1)"), F("10^x", "10^(")},
		{F("sinh", "sinh("), F("cosh", "cosh("), F("tanh", "tanh("), F("\xCF\x80", "\xCF\x80"), F("e", "e"), F("i", "i")},
		{F("abs", "abs("), O("!", "!"), O("%", "%"), O("\xC2\xB0", "\xC2\xB0"), F("root", "root("), F("cbrt", "cbrt(")},
		{BOTTOM_ROW},
	},
	{ // 2: cálculo, matrices y memoria
		{F("deriv", "deriv("), F("integ", "integ("), F("sum", "sum("), F("solve", "solve("), F("diff", "diff("), F("nCr", "nCr(")},
		{O("[", "["), O("]", "]"), O(";", ";"), F("det", "det("), F("inv", "inv("), F("trans", "trans(")},
		{F("dot", "dot("), F("cross", "cross("), F("norm", "norm("), F("linsolve", "linsolve("), F("ident", "ident("), F("mod", "mod(")},
		{{"MS", NULL, KA_MS, KS_CTL}, {"MR", NULL, KA_MR, KS_CTL}, {"M+", NULL, KA_MADD, KS_CTL},
		 {"M-", NULL, KA_MSUB, KS_CTL}, {"MC", NULL, KA_MC, KS_CTL}, F("round", "round(")},
		{BOTTOM_ROW},
	},
	{ // 3: vectores, complejos y cálculo vectorial (2.0)
		{O("\xE2\x88\xA0", "\xE2\x88\xA0"), F("i", "i"), F("conj", "conj("), F("arg", "arg("), F("\xE2\x86\x92pol", "topolar("), F("\xE2\x86\x92rect", "torect(")},
		{F("unit", "unit("), F("angle", "angle("), F("dot", "dot("), F("cross", "cross("), F("norm", "norm("), O(";", ";")},
		{F("grad", "grad("), F("div", "div("), F("rot", "rot("), O("[", "["), O("]", "]"), O(",", ",")},
		{F("P(\xCE\xBB)", "charpoly("), F("eigvals", "eigvals("), O(":=", ":="), I("x", "x"), I("y", "y"), I("z", "z")},
		{BOTTOM_ROW},
	},
	{ // 4: letras (variables y funciones)
		{I("a", "a"), I("b", "b"), I("c", "c"), I("d", "d"), I("f", "f"), I("g", "g")},
		{I("h", "h"), I("k", "k"), I("m", "m"), I("n", "n"), I("p", "p"), I("q", "q")},
		{I("r", "r"), I("s", "s"), I("t", "t"), I("u", "u"), I("v", "v"), I("w", "w")},
		{I("x", "x"), I("y", "y"), I("z", "z"), I("A", "A"), I("B", "B"), I("C", "C")},
		{BOTTOM_ROW},
	},
};

static const char *const page_names[KB_PAGES] = {"123", "f(x)", "C\xC3\xA1lc", "Vec/C", "abc"};

const char *kb_page_name(int page) { return page_names[page % KB_PAGES]; }

void kb_init(Keyboard *k, float y0, float h)
{
	memset(k, 0, sizeof *k);
	k->y0 = y0;
	k->h = h;
	k->fx = 0;
	k->fy = 0;
}

static void key_rect(const Keyboard *k, int r, int c, float *x, float *y, float *w, float *h)
{
	float kw = (float)BOT_W / KB_COLS, kh = k->h / KB_ROWS;
	*x = c * kw + 1.5f;
	*y = k->y0 + r * kh + 1.5f;
	*w = kw - 3.0f;
	*h = kh - 3.0f;
}

const KeyDef *kb_update(Keyboard *k, const Input *in, bool use_dpad)
{
	const KeyDef *hit = NULL;
	if (in->rep & KEY_Y) { k->page = (k->page + 1) % KB_PAGES; }
	if (use_dpad) {
		if (in->rep & KEY_DUP) { k->fy = (k->fy + KB_ROWS - 1) % KB_ROWS; k->show_focus = true; }
		if (in->rep & KEY_DDOWN) { k->fy = (k->fy + 1) % KB_ROWS; k->show_focus = true; }
		if (in->rep & KEY_DLEFT) { k->fx = (k->fx + KB_COLS - 1) % KB_COLS; k->show_focus = true; }
		if (in->rep & KEY_DRIGHT) { k->fx = (k->fx + 1) % KB_COLS; k->show_focus = true; }
		if (in->rep & KEY_A) {
			hit = &pages[k->page][k->fy][k->fx];
			k->flash = 6;
			k->flash_i = k->fy * KB_COLS + k->fx;
			k->show_focus = true;
		}
	}
	if (in->t_down && in->ty >= k->y0 && in->ty < k->y0 + k->h) {
		int c = in->tx * KB_COLS / BOT_W;
		int r = (int)((in->ty - k->y0) * KB_ROWS / k->h);
		if (c >= 0 && c < KB_COLS && r >= 0 && r < KB_ROWS) {
			hit = &pages[k->page][r][c];
			k->flash = 6;
			k->flash_i = r * KB_COLS + c;
			k->fx = c;
			k->fy = r;
			k->show_focus = false;   // con el táctil no se muestra el foco
		}
	}
	if (hit && hit->act == KA_PAGE) k->page = (k->page + 1) % KB_PAGES;
	if (k->flash > 0) k->flash--;
	return hit;
}

static u32 style_bg(int s)
{
	switch (s) {
	case KS_NUM: return KEY_NUM_BG;
	case KS_OP: return KEY_OP_BG;
	case KS_FN: return KEY_FN_BG;
	case KS_DEL: return KEY_DEL_BG;
	case KS_EXE: return KEY_EXE_BG;
	default: return KEY_CTL_BG;
	}
}

void kb_draw(const Keyboard *k)
{
	gfx_rect(0, k->y0, BOT_W, k->h, COL_BG);
	for (int r = 0; r < KB_ROWS; r++)
		for (int c = 0; c < KB_COLS; c++) {
			const KeyDef *d = &pages[k->page][r][c];
			float x, y, w, h;
			key_rect(k, r, c, &x, &y, &w, &h);
			u32 bg = style_bg(d->style);
			bool fl = k->flash > 0 && k->flash_i == r * KB_COLS + c;
			if (fl) bg = COL_ACCENT;
			gfx_cut_rect(x, y, w, h, CUT_S, bg);
			if (d->style == KS_EXE && !fl) gfx_rect(x, y, w, 1, COL_RUST_HI);   // canto de la chapa
			if (k->show_focus && k->fx == c && k->fy == r) gfx_cut_frame(x, y, w, h, CUT_S, 2, KEY_FOCUS);
			const char *lab = d->act == KA_PAGE ? page_names[(k->page + 1) % KB_PAGES] : d->label;
			float sz = strlen(lab) > 5 ? TS_SMALL : (strlen(lab) > 3 ? 0.46f : TS_NORMAL);
			// símbolos de un solo carácter (×, ÷, √, π, °): más grandes para leerse bien
			if ((unsigned char)lab[0] >= 0x80 && strlen(lab) <= 3) sz = 0.72f;
			if (strlen(lab) == 1 && strchr("+-^.,()=E", lab[0])) sz = 0.62f;
			u32 tc = fl ? COL_BG : (d->style == KS_EXE ? COL_ON_ACCENT : COL_TEXT);
			if (d->act == KA_PAGE) {
				gfx_text(x + w / 2, y + 1, 0.32f, COL_DIM, AL_CENTER, "P\xC3\xA1gina");
				gfx_text(x + w / 2, y + h / 2 - 3, 0.44f, COL_ACCENT, AL_CENTER, lab);
			} else {
				gfx_text(x + w / 2, y + h / 2 - gfx_line_height(sz) / 2 + 1, sz, tc, AL_CENTER, lab);
			}
		}
}
