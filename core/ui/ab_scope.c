// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scope as the simulator draws it (scope()): the band and its center, a bar a channel (the cursor's amber, the edges
// dim), the axis, and the cursor's box with its frequency and S-meter
#include <stdio.h>
#include "ab_scope.h"

#define P(n)		AB_PX(n)
#define LH14		ABF_LH14

void ab_scope_draw(const ab_scope_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	char main[12], sub[4], t[24];
	gfx_clear(AB_BG);
	ab_title("SCOPE");
	ab_sub(P(24), m->band, 0, "");
	// the sub line's right: "centre 446.100" and its small digits against the right edge
	abf_fq(m->center_hz, main, sub);
	snprintf(t, sizeof t, "centre %s", main);
	int32_t sb = ab_baseline(f, P(24) + ab_center(P(21) - LH14), LH14);
	abf_freq(f, P(215) - abf_freq_w(f, t, sub), sb, t, sub, AB_SUB);
	// .scope: 24 bars sharing 210 px with 2 px gaps, standing on the rule at 163.6
	int32_t bottom = P(163.6);
	for (int k = 0; k < AB_SCOPE_BARS; k++) {
		if (m->bars[k] == 0)
			continue;
		color_t c = k == m->mk ? AB_AMBER : (k < 2 || k > 21) ? AB_DIM : AB_GREEN;
		int32_t h = P(m->bars[k]);
		int32_t x0 = P(5) + P(212) * k / AB_SCOPE_BARS, x1 = P(5) + P(212) * (k + 1) / AB_SCOPE_BARS - P(2);
		ab_box(x0, bottom - h, x1 - x0, h, 1, 0, c, c, true);
	}
	ab_fill(0, bottom, P(220), P(1), AB_LN);
	// .axis
	int32_t ab = ab_baseline(f, P(166.6), LH14);
	ab_text(f, P(5), ab, m->left, AB_SUB, 0);
	ab_text(f, P(215) - ab_text_width(f, m->right, 0), ab, m->right, AB_SUB, 0);
	// .box.am.curs: amber frame, its three lines centered (2 px, then 8 px to the meter)
	int32_t by = P(191.4), bh = P(94.6);
	ab_box(P(4), by, P(212), bh, 3, 1, AB_AMBER, AB_BG, false);
	int32_t top = by + P(1) + ab_center(bh - P(2) - P(53));
	ab_text(f, P(11), ab_baseline(f, top, LH14), m->cursor, AB_DIM, 0);
	top += LH14 + P(2);
	abf_fq(m->cursor_hz, main, sub);
	abf_freq(fb, P(11), ab_baseline(fb, top, ABF_LH16), main, sub, AB_TX);
	top += ABF_LH16 + P(8);
	for (int i = 0; i < 16; i++)
		ab_box(P(11) + P(10) * i, top, P(7), P(7), 2, 0, AB_LN, i < m->smeter ? AB_GREEN : AB_LN, true);
	ab_bar_item_t it[2] = { { "P1", "Noter", 0, false }, { "⌂", "Retour", 0, true } };
	ab_bar(it, 2);
}
