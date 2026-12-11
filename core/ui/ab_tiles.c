// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The card's settings (ab_tiles.h), laid out as the simulator's CSS lays them out: .edh, .edn, .edf, .tiles.cmp, .hint
// and the bar. Lengths in 1/128 px (ab_text.h)
#include <stdio.h>
#include <string.h>
#include "ab_tiles.h"

#define P(n)		AB_PX(n)
#define LH14		2150		// line-height 1.2 at 14 px, as Chrome holds it
#define TILE_W		8533		// (220 - 8 - 12) / 3 = 66.6640625 px, Chrome's grid column
#define TILE_H		P(52)
// The selected tile: --focus-like fill and the card's color for its frame (.scr .tiles.cmp .tl.sel, color-mix)
#define SEL_FILL_A	RGB565(0x10, 0x18, 0x21)

// .edh: padding 6px 6px 0, 24 px high, items centered: the letter and "list · mode" (an ellipsis where it meets the
// badge), then the REGLAGES badge (12 px bold, 1 px border, radius 3, padding 0 4px, line-height 16px)
static void head(const ab_tiles_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_r14;
	int32_t bw = ab_text_width(fb, "REGLAGES", 0) + P(8) + P(2), bx = P(214) - bw;
	ab_box(bx, P(6), bw, P(18), 3, 1, AB_LN, AB_BG, false);
	ab_text(fb, bx + P(5), ab_baseline(fb, P(7), P(16)), "REGLAGES", AB_SUB, 0);
	int32_t top = P(6) + ab_center(P(18) - LH14), base = ab_baseline(f, top, LH14);
	ab_card_kind_t k = m->card == 'B' ? AB_CARD_B : AB_CARD_A;
	ab_letter(P(6), top, m->card, ab_card_color(k));
	int32_t right = bx - P(6);
	ab_clip(P(26), 0, right - P(26), P(24));
	ab_text_fit(f, P(26), base, m->head, AB_SUB, 0, right);
	gfx_clip_off();
}

// A tile's value: 14 px bold, or a frequency 13 px bold with letter-spacing -1px and its last digits small
// (.tl b:has(.fd), .tl .fd { font-size: .55em })
static void edit_text(const ab_tile_t *t, char out[8])
{
	size_t n = strlen(t->value), k = 0;
	for (size_t i = 0; i < 6; i++) {
		if (i == 3)
			out[k++] = '.';
		out[k++] = i < n ? t->value[i] : '_';
	}
	out[k] = '\0';
}

// The value's width, its small last digits ("00") left out when keep_sub is false
static int32_t value_w(const ab_tile_t *t, bool keep_sub)
{
	const ab_font_t *f = &ab_font_r14;
	if (t->edit) {
		char s[8];
		edit_text(t, s);
		return ab_text_width(f, s, -P(1)) + (keep_sub ? P(1) + ab_text_width(f, "00", 0) : 0);
	}
	if (!t->vsub[0])
		return ab_text_width(f, t->value, 0);
	return ab_text_width(f, t->value, -P(1)) + (keep_sub ? P(1) + ab_text_width(f, t->vsub, 0) : 0);
}

// .tl: 1 px border radius 3, padding 3px, its name over its value, 3 px apart, both centered (overflowing up and down
// alike when they are taller than the tile)
static void tile(const ab_tile_t *t, int32_t x, int32_t y, bool sel, color_t col)
{
	const ab_font_t *f = &ab_font_r14;
	if (sel)
		ab_box(x, y, TILE_W, TILE_H, 3, 1, col, SEL_FILL_A, true);
	else
		ab_box(x, y, TILE_W, TILE_H, 3, 1, AB_LN, AB_SUR, true);
	const int lines = 1;	// .tl span{white-space:nowrap}: the label stays on one line ("Son PTT")
	int32_t vh = t->vsub[0] ? LH14 : LH14;
	int32_t ch = lines * LH14 + P(3) + vh;
	int32_t top = y + P(1) + P(3) + ab_center(TILE_H - P(2) - P(6) - ch);
	ab_text(f, x + ab_center(TILE_W - ab_text_width(f, t->label, 0)), ab_baseline(f, top, LH14), t->label, AB_SUB, 0);
	// the value in the tile's content box (1 px border, 3 px padding): centered when it fits there, else a frequency's
	// small last digits left out, and what is still too wide cut with an ellipsis (.tl b { max-width: 100%;
	// text-overflow: ellipsis }: "Moyen…", "438.25…")
	int32_t room = TILE_W - P(2) - P(6), left = x + P(4);
	int32_t vt = top + lines * LH14 + P(3), base = ab_baseline(f, vt, LH14);
	bool keep_sub = value_w(t, true) <= room;
	int32_t vw = value_w(t, true), vx = vw <= room ? x + ab_center(TILE_W - vw) : left;
	int32_t right = left + room;
	if (t->edit) {
		// the digits typed, the blanks in blue (.tl b u), the dot after three, then the small "00" (.fd)
		char s[8];
		edit_text(t, s);
		for (size_t i = 0; s[i]; i++) {
			char c[2] = { s[i], 0 };
			vx = ab_text(f, vx, base, c, s[i] == '_' ? AB_BLUE : AB_TX, -P(1));
		}
		if (keep_sub)
			ab_text(f, vx + P(1), base, "00", AB_SUB, 0);
	} else if (t->vsub[0] && keep_sub) {
		vx = ab_text_fit(f, vx, base, t->value, AB_TX, -P(1), right);
		ab_text(f, vx + P(1), base, t->vsub, AB_SUB, 0);
	} else if (t->vsub[0]) {
		// too wide with its small digits: cut where the whole overflows, as the simulator's ellipsis ("438.25…")
		char all[AB_TEXT_MAX + 4];
		snprintf(all, sizeof all, "%s%s", t->value, t->vsub);
		ab_text_fit(f, vx, base, all, AB_TX, -P(1), right);
	} else {
		ab_text_fit(f, vx, base, t->value, AB_TX, 0, right);
	}
}

void ab_tiles_draw(const ab_tiles_t *m)
{
	const ab_font_t *f = &ab_font_r14;
	gfx_clear(AB_BG);
	color_t col = m->card == 'B' ? AB_AMBER : AB_BLUE;
	head(m);
	// .edn: 40 px bold, margin-left 5px, letter-spacing -1px, cut with an ellipsis 6 px from the right edge as the
	// home card's name (.big); .edf: padding 0 6px 2px, the frequency in --sub
	ab_text_fit(&ab_font_b40, P(5), ab_baseline(&ab_font_b40, P(24), P(42)), m->name, AB_TX, -P(1), P(214));
	int32_t base = ab_baseline(f, P(66), LH14);
	int32_t x = ab_text(f, P(6), base, m->freq, AB_SUB, 0);
	if (m->freq_sub[0])
		ab_text(&ab_font_r14, x + P(1), base, m->freq_sub, AB_SUB, 0);
	// .tiles.cmp: three columns, padding 5px 4px 4px, 6 px apart
	int32_t gy = P(66) + LH14 + P(2) + P(5);
	for (int i = 0; i < m->n; i++)
		tile(&m->t[i], P(4) + (TILE_W + P(6)) * (i % 3), gy + (TILE_H + P(6)) * (i / 3), i == m->sel, col);
	// .hint: padding 3px 5px, line-height 1.25
	int32_t rows = (m->n + 2) / 3, ht = gy + rows * TILE_H + (rows - 1) * P(6) + P(4) + P(3);
	ab_text(f, P(5), ab_baseline(f, ht, P(17.5)), m->hint, AB_SUB, 0);
	ab_bar_item_t it[2] = { { "◎", "Changer", 0, false }, { "⌂", "Retour", 0, true } };
	ab_bar_item_t ed[2] = { { "*", "Effacer", 0, false }, { "⌂", "Annuler", 0, true } };
	ab_bar(m->edit ? ed : it, 2);
}
