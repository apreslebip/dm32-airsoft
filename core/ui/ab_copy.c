// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Copy as the simulator draws it (copy()): 1 / 2 the frequency (bring the radio close), 2 / 2 the CTCSS (someone
// talks), then what was found
#include <stdio.h>
#include "ab_copy.h"

#define P(n)		AB_PX(n)
#define LH14		ABF_LH14

// .dig.c: the frequency 40 px bold (letter spacing -1) and its small digits, centered, its line from top
static void dig(int32_t top, uint32_t hz)
{
	const ab_font_t *fbig = &ab_font_b40;
	char main[12], sub[4];
	abf_fq(hz, main, sub);
	int32_t w = ab_text_width(fbig, main, -P(1)) + P(1) + ab_text_width(&ab_font_r14, sub, 0);
	int32_t base = ab_baseline(fbig, top, P(48)), x = ab_center(P(220) - w);
	x = ab_text(fbig, x, base, main, AB_TX, -P(1));
	ab_text(&ab_font_r14, x + P(1), base, sub, AB_SUB, 0);
}

void ab_copy_draw(const ab_copy_t *m)
{
	gfx_clear(AB_BG);
	ab_title("COPY");
	if (m->step == 1) {
		ab_sub(P(24), "1 / 2 · Fréquence", 0, "");
		static const char *const a[2] = { "Approcher la radio", "qui émet" };
		static const char *const b[2] = { "Elle doit émettre", "(PTT appuye)" };
		abf_lines(P(112), ABF_LH_HINT, a, 2, AB_SUB, true);
		abf_prog(P(10), P(162), P(200), m->permille, AB_GREEN);
		abf_lines(P(185), ABF_LH_HINT, b, 2, AB_SUB, true);
	} else if (m->step == 2) {
		ab_sub(P(24), "2 / 2 · CTCSS", 0, "");
		dig(P(113.5), m->hz);
		static const char *const a[2] = { "Quelqu'un parle :", "son CTCSS" };
		abf_lines(P(164.5), ABF_LH_HINT, a, 2, AB_SUB, true);
		abf_prog(P(10), P(214.5), P(200), m->permille, AB_GREEN);
	} else {
		ab_sub(P(24), "Trouvé", 0, "");
		dig(P(134.6), m->hz);
		char t[16];
		snprintf(t, sizeof t, "CTCSS %s", m->ctcss[0] ? m->ctcss : "OFF");
		const char *l[1] = { t };
		abf_lines(P(184.6), LH14, l, 1, AB_TX, true);
		ab_bar_item_t it[2] = { { "OK", "Sur", 'A', false }, { "P1", "Noter", 0, false } };
		ab_bar(it, 2);
		return;
	}
	ab_bar_item_t it[1] = { { "⌂", "Arrêter", 0, true } };
	ab_bar(it, 1);
}
