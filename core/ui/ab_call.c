// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The transmit and receive screens (ab_call.h), laid out as the simulator's CSS lays them out: .fullc, .txh / .rxh,
// .card.tx / .card.rx, .idg centered between the header line and .sig. Lengths in 1/128 px (ab_text.h)
#include <stdio.h>
#include <string.h>
#include "ab_call.h"

#define P(n)		AB_PX(n)
#define LH14		2150		// line-height 1.2 at 14 px, as Chrome holds it
#define LH16		2457		// line-height 1.2 at 16 px (19.1953125)
#define IN_X		P(11)
#define IN_W		P(198)
#define FULL_H		P(286)		// .fullc { height: 286px }: the screen above the bar

static void bar(const ab_call_t *c)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b14;
	int32_t y = P(286);
	ab_fill(0, y, P(220), P(24), AB_BG);
	ab_fill(0, y, P(220), P(1), AB_LN);
	int32_t top = y + P(1) + ab_center(P(24) - P(1) - LH14), base = ab_baseline(f, top, LH14);
	int32_t x = ab_text(fb, P(5), base, c->key1, AB_TX, 0) + P(3);		// .bb b { margin-right: 3px }
	x = ab_text(f, x, base, c->act1, AB_SUB, 0);
	if (c->key2[0]) {
		// a second group: space-between puts it against the right edge, or right after the first when they don't
		// both fit (no space left to share: they pack from the start and the second runs past the edge)
		// the second group shrinks to what is left and ends with an ellipsis (.bb>span:last-child)
		int32_t w = ab_text_width(fb, c->key2, 0) + P(3) + ab_text_width(f, c->act2, 0);
		int32_t x2 = P(215) - w > x ? P(215) - w : x;
		ab_clip(x2, P(286), P(215) - x2, P(24));
		x = ab_text(fb, x2, base, c->key2, AB_TX, 0) + P(3);
		ab_text_fit(f, x, base, c->act2, AB_SUB, 0, P(215));
		gfx_clip_off();
	}
}

// A 16 px line: the dim start, then the rest in the text color
static void to_line(const ab_call_t *c, int32_t top)
{
	int32_t base = ab_baseline(&ab_font_r16, top, LH16);
	int32_t x = ab_text(&ab_font_r16, IN_X, base, c->to_em, AB_SUB, 0);
	ab_text(&ab_font_r16, x, base, c->to, AB_TX, 0);
}

// .idg .tags { height: 21px }: the role in a box (receive), or the frequency and its small digits, then 12 px on
static void tags_line(const ab_call_t *c, int32_t top)
{
	const ab_font_t *f = &ab_font_r16;
	line_t l = line_box(f, P(19), c->tag1_sub[0] ? &ab_font_r992 : NULL, P(19));
	int32_t base = ab_baseline_at(top, l.base);
	int32_t x = IN_X;
	if (c->tag_role[0]) {
		// .rtag: 1 px border, padding 0 3px, min-width 40px, line-height 15px, 12 px bold, centered in the 21 px line
		const ab_font_t *fr = &ab_font_b12;
		int32_t w = ab_text_width(fr, c->tag_role, 0) + P(6) + P(2);
		if (w < P(40))
			w = P(40);
		int32_t rt = top + ab_center(P(21) - P(17));
		ab_box(x, rt, w, P(17), 2, 1, AB_SUB, AB_SUR, false);
		ab_text(fr, x + ab_center(w - ab_text_width(fr, c->tag_role, 0)), ab_baseline(fr, rt + P(1), P(15)), c->tag_role,
			AB_SUB, 0);
		x += w + P(12);
	}
	x = ab_text(f, x, base, c->tag1, AB_TX, 0);
	if (c->tag1_sub[0])
		x = ab_text(&ab_font_r992, x + P(1), base, c->tag1_sub, AB_SUB, 0);	// .fd { margin-left: 1px }
	if (c->tag2[0])
		ab_text(f, x + P(12), base, c->tag2, AB_TX, 0);
}

void ab_call_draw(const ab_call_t *c)
{
	color_t col = c->rx ? AB_BLUE : AB_RED;
	gfx_clear(AB_BG);
	// .txh / .rxh: margin 5px 4px 0, padding 2px 6px, 14 px bold, white on red or dark on blue, top corners round
	int32_t band_y = P(5), band_h = P(4) + LH14;
	ab_box_c(P(4), band_y, P(212), band_h, 3, 0, col, col, true, AB_TL | AB_TR);
	color_t ink = c->rx ? AB_BFG : RGB565(0xFF, 0xFF, 0xFF);
	int32_t base = ab_baseline(&ab_font_b14, band_y + P(2), LH14);
	char t[8];
	snprintf(t, sizeof t, "%u:%02u", c->seconds / 60u, c->seconds % 60u);
	ab_text(&ab_font_b14, P(10), base, c->rx ? "RECEPTION" : "EMISSION", ink, 0);
	ab_text(&ab_font_b14, P(210) - ab_text_width(&ab_font_b14, t, 0), base, t, ink, 0);

	// the card: from the band to the bar, its bottom corners round, padding 4px 6px 8px
	int32_t card_y = band_y + band_h;
	ab_box_c(P(4), card_y, P(212), FULL_H - card_y, 3, 1, col, AB_SUR, true, AB_BL | AB_BR);
	int32_t hd = card_y + P(1) + P(4);
	const ab_font_t *f = &ab_font_r14;
	ab_card_kind_t k = c->card == 'B' ? AB_CARD_B : c->card == 'S' ? AB_CARD_SCAN : AB_CARD_A;
	int32_t hb = ab_baseline(f, hd, LH14);
	ab_letter(IN_X, ab_baseline_raw(f, hd, LH14), hb, P(16), P(14), c->card, ab_card_color(k), true);
	ab_text(f, IN_X + P(20), hb, c->list, AB_SUB, 0);

	// .sig at the bottom: the meter's name, its 16 squares 10 px high (they shrink to share 198 px with 3 px gaps),
	// then the TOT line (kept, hidden, when there is none)
	int32_t sig_h = LH14 + P(4) + P(6) + P(10) + P(4) + LH14;
	int32_t sig = FULL_H - P(1) - P(8) - sig_h;
	ab_text(f, IN_X, ab_baseline(f, sig, LH14), c->meter, AB_SUB, 0);
	int32_t sm = sig + LH14 + P(4) + P(6), cw = (IN_W - P(3) * 15) / 16;
	for (int i = 0; i < 16; i++)
		ab_box(IN_X + (cw + P(3)) * i, sm, cw, P(10), 2, 0, AB_LN, i < c->lit ? AB_GREEN : AB_LN, true);
	if (c->tot[0]) {
		int32_t tt = sm + P(10) + P(4), tb = ab_baseline(f, tt, LH14);
		ab_text(f, IN_X, tb, "TOT", AB_SUB, 0);
		ab_text(f, IN_X + IN_W - ab_text_width(f, c->tot, 0), tb, c->tot, AB_TX, 0);
	}

	// .idg: the big line, then the "to" line and the tags (their order swapped on receive), 4 px apart, centered in
	// what the header line and .sig leave (margin: auto 0)
	int32_t idg_h = P(42) + P(4) + LH16 + P(4) + P(21);
	int32_t free = sig - (hd + LH14) - idg_h;
	int32_t idg = hd + LH14 + ab_center(free);
	const ab_font_t *fbig = &ab_font_b40;
	int32_t bb = ab_baseline(fbig, idg, P(42));
	// .big .ar { top: -.09em }: the arrow 3.6 px up
	int32_t ab = ab_baseline(fbig, idg - AB_PX(3.6), P(42));
	// .big { margin: 0 6px 0 -1px; letter-spacing: -1px; text-overflow: ellipsis }: the line, arrow included, ends
	// with an ellipsis where it would pass the right margin
	int32_t x = IN_X - P(1), right = IN_X + IN_W - P(6);
	char s[AB_TEXT_MAX + 2];
	ab_clip(x, idg, right - x, P(42));
	if (c->arrow && !c->rx) {
		x = ab_text(fbig, x, ab, "→", AB_TX, -P(1));
		snprintf(s, sizeof s, " %s", c->big);
		ab_text_fit(fbig, x, bb, s, AB_TX, -P(1), right);
	} else {
		snprintf(s, sizeof s, c->arrow ? "%s " : "%s", c->big);
		int32_t arrow = c->arrow ? ab_text_width(fbig, "→", -P(1)) : 0;
		if (x + ab_text_width(fbig, s, -P(1)) + arrow <= right) {
			x = ab_text(fbig, x, bb, s, AB_TX, -P(1));
			if (c->arrow)
				ab_text(fbig, x, ab, "→", AB_TX, -P(1));
		} else {
			ab_text_fit(fbig, x, bb, s, AB_TX, -P(1), right);
		}
	}
	gfx_clip_off();
	int32_t y2 = idg + P(42) + P(4);
	if (c->tags_first) {
		tags_line(c, y2);
		to_line(c, y2 + P(21) + P(4));
	} else {
		to_line(c, y2);
		tags_line(c, y2 + LH16 + P(4));
	}
	bar(c);
}
