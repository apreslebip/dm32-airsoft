// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Radio FM as the simulator draws it (fm()): the station's frequency large, the dial's ticks and its green needle,
// the stations either side under it
#include <stdio.h>
#include "ab_fm.h"

#define P(n)		AB_PX(n)
#define LH14		ABF_LH14

void ab_fm_draw(const ab_fm_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fbig = &ab_font_b40;
	gfx_clear(AB_BG);
	ab_title("RADIO FM");
	ab_sub(P(24), m->sub_l, 0, m->sub_r);
	// .dig.c: "98.5" and " MHz" small, both with letter spacing -1, centered
	const char *mhz = " MHz";
	int32_t w = ab_text_width(fbig, m->freq, -P(1)) + ab_text_width(f, mhz, -P(1));
	int32_t base = ab_baseline(fbig, P(109.6), P(48));
	int32_t x = ab_text(fbig, ab_center(P(220) - w), base, m->freq, AB_TX, -P(1));
	ab_text(f, x, base, mhz, AB_SUB, -P(1));
	// .dial: 20 ticks 10 px apart (every fourth long and white), a rule under them, the needle in the middle
	int32_t bottom = P(204.6);
	for (int k = 0; k < 20; k++) {
		bool l = k % 4 == 0;
		int32_t h = l ? P(18) : P(10);
		ab_fill(P(15) + P(10) * k, bottom - h, P(1), h, l ? AB_TX : AB_SUB);
	}
	ab_fill(P(5), bottom, P(210), P(1), AB_LN);
	ab_fill(P(110), P(165.6), P(2), P(39), AB_GREEN);
	// .axis: "◀ prev" and "next ▶" (the triangles drawn: the fonts have none)
	int32_t ab = ab_baseline(f, P(207.6), LH14), cw = ab_text_width(f, " ", 0);
	char t[16];
	abf_tri(P(5) + P(1), P(211), P(10), true, AB_SUB);
	snprintf(t, sizeof t, " %s", m->prev);
	ab_text(f, P(5) + cw, ab, t, AB_SUB, 0);
	snprintf(t, sizeof t, "%s ", m->next);
	ab_text(f, P(215) - cw - ab_text_width(f, t, 0), ab, t, AB_SUB, 0);
	abf_tri(P(215) - cw + P(1), P(211), P(10), false, AB_SUB);
	ab_bar_item_t it[2] = { { "OK", "Chercher", 0, false }, { "◎", "Station", 0, false } };
	ab_bar(it, 2);
}
