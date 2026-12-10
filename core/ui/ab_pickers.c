// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The list screens around the card (ab_pickers.h) as the simulator draws them: notes(), picker(), bpick(), sousA(),
// scanlist(), nom(), aqui(). Lengths in 1/128 px (ab_text.h)
#include <stdio.h>
#include <string.h>
#include "ab_pickers.h"

#define P(n)		AB_PX(n)
#define LH14		2150		// line-height 1.2 at 14 px
#define LH16		2457		// line-height 1.2 at 16 px
#define LHH		P(17.5)		// .hint: line-height 1.25 at 14 px
#define BAR_TOP		P(286)

// .sb with the card's letter first (SB(['A · canal','a'])): the letter outlined in the card's color, in --sub, then
// the rest of the title
static void title_card(char card, const char *rest)
{
	const ab_font_t *f = &ab_font_r14;
	ab_title("");
	int32_t top = ab_center(P(24) - LH14), base = ab_baseline(f, top, LH14);
	ab_card_kind_t k = card == 'B' ? AB_CARD_B : AB_CARD_A;
	ab_box(P(6), top, P(16), P(16), 2, 1, ab_card_color(k), AB_BG, false);
	char s[2] = { card, 0 };
	ab_text(f, P(7) + ab_center(P(14) - ab_text_width(f, s, 0)), base, s, AB_SUB, 0);
	ab_text(f, P(26), base, rest, AB_SUB, 0);
}

// Cuts s where it wraps in a box room wide: the first line in l1, the rest in l2 (empty when it fits on one line)
static int wrap(const ab_font_t *f, const char *s, int32_t room, char *l1, char *l2, size_t n)
{
	snprintf(l1, n, "%s", s);
	l2[0] = '\0';
	if (ab_text_width(f, s, 0) <= room)
		return 1;
	for (size_t i = strlen(s); i > 0; i--) {
		if (s[i - 1] != ' ' || i - 1 >= n)
			continue;
		memcpy(l1, s, i - 1);
		l1[i - 1] = '\0';
		if (ab_text_width(f, l1, 0) <= room) {
			snprintf(l2, n, "%s", s + i);
			return 2;
		}
	}
	snprintf(l1, n, "%s", s);
	return 1;
}

// The value and its small digits, their width
static int32_t right_w(const ab_pk_row_t *r)
{
	const ab_font_t *f = &ab_font_r14;
	if (!r->right[0])
		return 0;
	return ab_text_width(f, r->right, 0) + (r->right_sub[0] ? P(1) + ab_text_width(f, r->right_sub, 0) : 0);
}

static void right_draw(const ab_pk_row_t *r, int32_t base, bool sel)
{
	const ab_font_t *f = &ab_font_r14;
	if (!r->right[0])
		return;
	int32_t x = ab_text(f, P(215) - right_w(r), base, r->right, r->cur ? AB_BLUE : sel ? AB_TX : AB_SUB, 0);
	if (r->right_sub[0])
		ab_text(f, x + P(1), base, r->right_sub, AB_SUB, 0);
}

// The name's x and the room it has on a one-line row
static int32_t name_x(const ab_pk_row_t *r)
{
	return r->tag[0] ? P(50) : P(5);
}

static int name_lines(const ab_pk_row_t *r)
{
	if (r->sub[0])
		return 1;
	char l1[AB_TEXT_MAX], l2[AB_TEXT_MAX];
	int32_t rw = right_w(r);
	return wrap(&ab_font_b16, r->name, P(215) - name_x(r) - (rw ? rw + P(5) : 0), l1, l2, sizeof l1);
}

// .scr>.row { flex: 1 1 auto }: each row its natural height (min-height 34 px, a wrapped name a line more, 46 px
// with a second line) plus its rule, then an equal share of what is left
static void rows_layout(const ab_pk_rows_t *m, int32_t y0, int32_t y1, int32_t *top, int32_t *h)
{
	int32_t nat[AB_PK_ROWS], sum = 0;
	for (int i = 0; i < m->n; i++) {
		const ab_pk_row_t *r = &m->r[i];
		nat[i] = (r->sub[0] ? P(46) : P(34) + P(19) * (name_lines(r) - 1)) + (i < m->n - 1 ? P(1) : 0);
		sum += nat[i];
	}
	int32_t share = m->n > 0 && y1 - y0 > sum ? (y1 - y0 - sum) / m->n : 0, y = y0;
	for (int i = 0; i < m->n; i++) {
		top[i] = y;
		h[i] = nat[i] + share;
		y += h[i];
	}
}

// .row (ROW()): see ab_pk_row_t
static void row_draw(const ab_pk_row_t *r, int32_t y, int32_t h, bool sel, ab_ctx_t ctx, bool last)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	int32_t inner = h - (last ? 0 : P(1));
	if (sel)
		ab_box(0, y, P(220), inner, 3, 1, ab_sel_frame(ctx), ab_sel_fill(ctx), true);
	if (!last)
		ab_fill(0, y + h - P(1), P(220), P(1), AB_LN);
	int32_t x = name_x(r);
	if (r->tag[0]) {
		// .tg: 40 x 17, 1 px border in --sub, radius 2, its text centered on a 15 px line (above the second line's
		// height when there is one: margin-bottom 19px)
		int32_t ty = y + ab_center(inner - (r->sub[0] ? P(36) : P(17)));
		ab_box(P(5), ty, P(40), P(17), 2, 1, AB_SUB, AB_BG, false);
		ab_text(f, P(5) + ab_center(P(40) - ab_text_width(f, r->tag, 0)), ab_baseline(f, ty + P(1), P(15)), r->tag,
			AB_SUB, 0);
	}
	if (r->sub[0]) {
		// the small digits after the name make its line 20 px (.nm b with a .fd)
		int32_t nh = r->name_sub[0] ? P(20) : P(19), bt = y + ab_center(inner - nh - P(19));
		int32_t e = ab_text_fit(fb, x, ab_baseline(fb, bt, P(19)), r->name, AB_TX, 0, P(215));
		if (r->name_sub[0])
			ab_text(f, e + P(1), ab_baseline(f, bt, P(19)), r->name_sub, AB_SUB, 0);
		int32_t base = ab_baseline(f, bt + nh + P(3), P(16)), rw = right_w(r);
		ab_text_fit(f, x, base, r->sub, AB_SUB, 0, P(215) - (rw ? rw + P(6) : 0));
		right_draw(r, base, sel);
		return;
	}
	char l1[AB_TEXT_MAX], l2[AB_TEXT_MAX];
	int32_t rw = right_w(r), room = P(215) - x - (rw ? rw + P(5) : 0);
	int n = wrap(fb, r->name, room, l1, l2, sizeof l1);
	int32_t bt = y + ab_center(inner - P(19) * n);
	int32_t e = ab_text_fit(fb, x, ab_baseline(fb, bt, P(19)), l1, AB_TX, 0, x + room);
	if (n == 2)
		ab_text_fit(fb, x, ab_baseline(fb, bt + P(19), P(19)), l2, AB_TX, 0, x + room);
	else if (r->name_sub[0])
		ab_text(f, e + P(1), ab_baseline(f, bt, P(19)), r->name_sub, AB_SUB, 0);
	right_draw(r, ab_baseline(f, y + ab_center(inner - LH14), LH14), sel);
}

static void rows_draw(const ab_pk_rows_t *m, int32_t y0, ab_ctx_t ctx)
{
	int32_t top[AB_PK_ROWS], h[AB_PK_ROWS];
	rows_layout(m, y0, BAR_TOP, top, h);
	for (int i = 0; i < m->n; i++)
		row_draw(&m->r[i], top[i], h[i], i == m->sel, ctx, i == m->n - 1);
}

// .hint.c: one line centered in what is left between y0 and the bar
static void hint_center(int32_t y0, const char *s)
{
	const ab_font_t *f = &ab_font_r14;
	int32_t top = y0 + ab_center(BAR_TOP - y0 - P(23.5)) + P(3);
	ab_text(f, ab_center(P(220) - ab_text_width(f, s, 0)), ab_baseline(f, top, LHH), s, AB_SUB, 0);
}

void ab_notes_draw(const ab_pk_rows_t *m)
{
	gfx_clear(AB_BG);
	ab_title("NOTES");
	char s[40];
	snprintf(s, sizeof s, "%u note%s, récentes en haut", (unsigned)m->total, m->total > 1 ? "s" : "");
	ab_sub(P(24), s, 0, "");
	if (m->n)
		rows_draw(m, P(46), AB_CTX_SCAN);
	else
		hint_center(P(46), "Aucune note");
	ab_bar_item_t it[2] = { { "P1", "Ranger", 0, false }, { "*", "Effacer", 0, false } };
	ab_bar(it, 2);
}

// .lq: the list's name in bold, "Défiler ◎" against the right edge (padding 4px 5px 6px, 29 px high)
static int32_t list_head(int32_t y, const char *list)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	char up[AB_TEXT_MAX];
	size_t i;
	for (i = 0; list[i] && i < sizeof up - 1; i++)
		up[i] = list[i] >= 'a' && list[i] <= 'z' ? (char)(list[i] - 32) : list[i];
	up[i] = '\0';
	int32_t kx = P(217) - ab_text_width(fb, "◎", 0), dx = kx - P(6) - ab_text_width(f, "Défiler", 0);
	ab_text_fit(fb, P(5), ab_baseline(fb, y + P(4), LH16), up, AB_TX, 0, dx - P(6));
	ab_text(f, dx, ab_baseline(f, y + P(5.188), LH14), "Défiler", AB_SUB, 0);
	ab_text(fb, kx, ab_baseline(fb, y + P(4.578), P(16)), "◎", AB_TX, 0);
	return y + P(29.188);
}

void ab_picker_draw(const ab_pk_rows_t *m, const char *list, char card)
{
	gfx_clear(AB_BG);
	int32_t y = 0;
	if (card == 'A') {
		title_card('A', " · CANAL");
		y = P(24);
	}
	y = list_head(y, list);
	rows_draw(m, y, card == 'A' ? AB_CTX_A : AB_CTX_B);
	ab_bar_item_t it[1] = { { "⌂", "Retour", 0, true } };
	ab_bar(it, 1);
}

// .opt: margin 5px 4px 0, 1 px border with a 4 px left one in the option's color, radius 3, padding 6px 8px, the
// card's letter (38 px square) then its name and its line; the three share the height (flex: 1 1 auto)
void ab_sousa_draw(uint8_t sel)
{
	const struct {	// not static: the colors are the theme's, read at run time
		char letter;
		ab_ctx_t ctx;
		color_t col;
		const char *name, *line;
	} o[3] = {
		{ 'B', AB_CTX_B, AB_AMBER, "Canal", "Ecouter un 2e canal" },
		{ 'S', AB_CTX_SCAN, AB_VIOLET, "Scan", "Scanner une liste ou la bande" },
		{ 'A', AB_CTX_A, AB_BLUE, "Rien", "Simple écoute" },
	};
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	gfx_clear(AB_BG);
	// .sub2 with the card's letter inline (14 px square, outlined): the letter's box pushes the line half a pixel down
	ab_fill(0, P(21), P(220), P(1), AB_LN);
	int32_t base = ab_baseline(f, ab_center(P(21) - LH14) + P(0.5), LH14);
	int32_t lx = ab_text(f, P(5), base, "Quoi sous ", AB_SUB, 0);
	ab_box(lx, P(3.594), P(14), P(14), 2, 1, AB_BLUE, AB_BG, false);
	ab_text(f, lx + P(1) + ab_center(P(12) - ab_text_width(f, "A", 0)), base, "A", AB_BLUE, 0);
	ab_text(f, lx + P(18), base, " ?", AB_SUB, 0);
	char l1[3][AB_TEXT_MAX], l2[3][AB_TEXT_MAX];
	int32_t ch[3], h[3], sum = 0;
	for (int i = 0; i < 3; i++) {
		int n = wrap(f, o[i].line, P(143), l1[i], l2[i], sizeof l1[i]);
		ch[i] = LH16 + n * LH14;
		h[i] = (ch[i] > P(38) ? ch[i] : P(38)) + P(14);
		sum += h[i];
	}
	int32_t y0 = P(27), share = (P(281) - y0 - P(10) - sum) / 3, y = y0;
	for (int i = 0; i < 3; i++) {
		h[i] += share;
		bool s = i == sel;
		color_t border = s ? ab_sel_frame(o[i].ctx) : AB_LN;
		color_t left = i == 2 ? (s ? AB_BLUE : AB_DIM) : s ? border : o[i].col;
		ab_box(P(4), y, P(212), h[i], 3, 1, border, s ? ab_sel_fill(o[i].ctx) : AB_SUR, true);
		ab_box_c(P(4), y, P(4), h[i], 3, 0, left, left, true, AB_TL | AB_BL);
		int32_t mid = y + h[i] / 2;
		// the letter: filled in its color when selected (.opt.sel b .lt), outlined otherwise
		bool fill = s;
		int32_t ly = mid - P(19);
		ab_box(P(16), ly, P(38), P(38), 4, 1, o[i].col, o[i].col, fill);
		char c[2] = { o[i].letter, 0 };
		ab_text(fb, P(17) + ab_center(P(36) - ab_text_width(fb, c, -P(1))), ab_baseline(fb, ly + P(1), P(36)), c,
			fill ? AB_BFG : o[i].col, -P(1));
		int32_t t = mid - ch[i] / 2;
		ab_text(fb, P(64), ab_baseline(fb, t, LH16), o[i].name, AB_TX, 0);
		ab_text(f, P(64), ab_baseline(f, t + LH16, LH14), l1[i], AB_SUB, 0);
		if (l2[i][0])
			ab_text(f, P(64), ab_baseline(f, t + LH16 + LH14, LH14), l2[i], AB_SUB, 0);
		y += h[i] + P(5);
	}
	ab_bar_item_t it[1] = { { "⌂", "Retour", 0, true } };
	ab_bar(it, 1);
}

void ab_scanlist_draw(const ab_pk_rows_t *m)
{
	gfx_clear(AB_BG);
	ab_title("SCAN · LISTE");
	ab_sub(P(24), "Quoi balayer ?", 0, "");
	rows_draw(m, P(46), AB_CTX_SCAN);
	ab_bar_item_t it[1] = { { "⌂", "Retour", 0, true } };
	ab_bar(it, 1);
}

// .field (margin 4px, 1 px blue border, radius 3, padding 2px 6px, 16 px bold) then .hint: the keypad's letters in
// three columns spread across (.kp), and "* effacer" two lines under; both centered between the sub line and the bar
void ab_nom_draw(const char *list, const char *name)
{
	static const char *const kp[9] = { "2 ABC", "3 DEF", "4 GHI", "5 JKL", "6 MNO", "7 PQRS", "8 TUV", "9 WXYZ",
					   "0 espace" };
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	gfx_clear(AB_BG);
	ab_title("NOM DU CANAL");
	ab_sub(P(24), list, 0, "");
	int32_t fh = LH16 + P(6), hh = P(6) + 5 * LHH;
	int32_t fy = P(46) + ab_center(BAR_TOP - P(46) - (fh + P(4) + hh));
	ab_box(P(4), fy, P(212), fh, 3, 1, AB_BLUE, AB_BG, false);
	int32_t x = ab_text_fit(fb, P(11), ab_baseline(fb, fy + P(3), LH16), name, AB_TX, 0, P(200));
	ab_text(fb, x, ab_baseline(fb, fy + P(3), LH16), "|", AB_BLUE, 0);
	int32_t hy = fy + fh + P(4) + P(3);
	int32_t cw[3] = { 0, 0, 0 }, sum = 0;
	for (int i = 0; i < 9; i++) {
		int32_t w = ab_text_width(f, kp[i], 0);
		if (w > cw[i % 3])
			cw[i % 3] = w;
	}
	sum = cw[0] + cw[1] + cw[2];
	int32_t gap = (P(210) - sum) / 2, cx[3] = { P(5), P(5) + cw[0] + gap, P(5) + cw[0] + cw[1] + 2 * gap };
	for (int i = 0; i < 9; i++)
		ab_text(f, cx[i % 3], ab_baseline(f, hy + (i / 3) * LHH, LHH), kp[i], AB_SUB, 0);
	ab_text(f, P(5), ab_baseline(f, hy + 4 * LHH, LHH), "* effacer", AB_SUB, 0);
	ab_bar_item_t it[1] = { { "⌂", "Annuler", 0, true } };
	ab_bar(it, 1);
}

void ab_aqui_draw(const ab_pk_rows_t *m, const char *current)
{
	gfx_clear(AB_BG);
	title_card('A', " QUI");
	char s[48];
	snprintf(s, sizeof s, "Actuel : %s", current);
	ab_sub(P(24), s, 0, "");
	if (m->n)
		rows_draw(m, P(46), AB_CTX_A);
	else
		hint_center(P(46), "Aucun contact");
	ab_bar(NULL, 0);
}

