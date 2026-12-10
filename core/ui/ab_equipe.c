// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Equipe and Fiche as the simulator draws them (equipe(), fiche()): the team's rows, a role tag, the name over the
// cards and the age of the position, the distance and direction on the right; one player's card, the distance large
// with an arrow, and the note under it
#include <stdio.h>
#include <string.h>
#include "ab_equipe.h"

#define P(n)		AB_PX(n)
#define LH14		ABF_LH14

int ab_dir_index(const char *dir)
{
	static const char *const d[8] = { "N", "NE", "E", "SE", "S", "SO", "O", "NO" };
	for (int i = 0; i < 8; i++)
		if (strcmp(dir, d[i]) == 0)
			return i;
	return -1;
}

// .tg: the role in a 40 x 17 box with a 1 px border
static void tag(int32_t x, int32_t top, const char *role)
{
	const ab_font_t *f = &ab_font_r14;
	int32_t w = ab_text_width(f, role, 0) + P(6);	// padding 0 2px, border 1px
	if (w < P(40))
		w = P(40);
	ab_box(x, top, w, P(17), 2, 1, AB_SUB, AB_BG, false);
	ab_text(f, x + ab_center(w - ab_text_width(f, role, 0)), ab_baseline(f, top + P(1), P(15)), role, AB_SUB, 0);
}

static void mate_row(const ab_mate_row_t *m, int32_t y, int32_t h, bool sel, bool last)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	int32_t inner = h - (last ? 0 : P(1));
	if (sel)
		ab_box(0, y, P(220), inner, 3, 1, ab_sel_frame(AB_CTX_APPS), ab_sel_fill(AB_CTX_APPS), true);
	if (!last)
		ab_fill(0, y + h - P(1), P(220), P(1), AB_LN);
	// the tag sits centered on the name's line (.sl) .tg { margin-bottom: 19px }); none without a role (the radio has
	// none: the mission brings them)
	if (m->role[0])
		tag(P(5), y + ab_center(inner - P(36)) - P(0.05), m->role);
	int32_t nm = y + ab_center(inner - (m->has_pos ? P(39) : P(38)));
	if (m->has_pos)
		ab_text(fb, P(50), ab_baseline(fb, nm, P(19)), m->name, AB_TX, 0);
	else
		ab_text(f, P(50), ab_baseline(fb, nm, P(19)), m->name, AB_SUB, 0);
	// .sl: the cards (outlined), then the age or the state; the place on the right
	int32_t sl = nm + P(22), base = ab_baseline(f, sl + (m->has_pos ? P(1) : 0), P(16)), x = P(50);
	for (const char *c = m->cards; *c; c++) {
		abf_chip(x, sl, P(16), f, *c, false, P(2));
		x += P(19);
	}
	char t[24];
	if (!m->cards[0])
		x = ab_text(f, x, base, "aucun canal", AB_SUB, 0);
	if (m->state[0])
		snprintf(t, sizeof t, " %s", m->state);
	else if (m->has_pos)
		snprintf(t, sizeof t, " %s", m->age);
	else
		t[0] = 0;
	if (t[0])
		ab_text(f, x, base, t, AB_SUB, 0);
	if (m->has_pos)
		snprintf(t, sizeof t, "%s %s", m->dist, m->dir);
	else
		snprintf(t, sizeof t, "—");
	ab_text(f, P(215) - ab_text_width(f, t, 0), base, t, sel && m->has_pos ? AB_TX : AB_SUB, 0);
}

void ab_equipe_draw(const ab_equipe_t *e)
{
	gfx_clear(AB_BG);
	ab_title("EQUIPE");
	ab_sub(P(24), e->sub, 0, "");
	// .scr>.row: each its content (39 px, 38 for the last) and its rule, then an equal share of what is left
	int32_t natural = e->n > 0 ? P(40) * (e->n - 1) + P(38) : 0;
	int32_t share = e->n > 0 && P(240) > natural ? (P(240) - natural) / e->n : 0, y = P(46);
	for (int i = 0; i < e->n; i++) {
		bool last = i == e->n - 1;
		int32_t h = (last ? P(38) : P(40)) + share;
		mate_row(&e->m[i], y, h, i == e->sel, last);
		y += h;
	}
	ab_bar_item_t it[1] = { { "OK", "Fiche", 0, false } };
	ab_bar(it, 1);
}

static const char NOTE[] = "La flèche montre la direction sur une carte, pas par rapport à vous.";

void ab_fiche_draw(const ab_mate_row_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16, *fbig = &ab_font_b40;
	gfx_clear(AB_BG);
	char title[AB_TEXT_MAX];
	size_t i = 0;
	for (; m->name[i] && i < sizeof title - 1; i++)
		title[i] = m->name[i] >= 'a' && m->name[i] <= 'z' ? (char)(m->name[i] - 32) : m->name[i];
	title[i] = 0;
	ab_title(title);
	// The card and the note share what is under the title (both flex: 1 1 auto, 5 px apart): each its natural height
	// plus half of what is left
	int lines = abf_wrap(f, P(10), 0, P(200), LH14, NOTE, AB_SUB, false);
	int32_t nc = m->has_pos ? P(114.6) : P(68), nn = P(8) + LH14 * lines;
	int32_t free = P(253) - nc - nn, ch = nc + (free > 0 ? free / 2 : 0);
	int32_t cy = P(28);
	ab_box(P(4), cy, P(212), ch, 3, 1, AB_GREEN, AB_SUR, true);
	int32_t it = cy + P(5), ib = cy + ch - P(7);
	// .hd: the role, the state, the age of the position on the right
	const ab_font_t *fr = &ab_font_r14;
	int32_t tw = 0;
	if (m->role[0]) {
		tw = ab_text_width(fr, m->role, 0) + P(8);
		if (tw < P(40))
			tw = P(40);
		ab_box(P(11), it, tw, P(17), 2, 1, AB_SUB, AB_SUR, false);
		ab_text(fr, P(11) + ab_center(tw - ab_text_width(fr, m->role, 0)), ab_baseline(fr, it + P(1), P(15)),
			m->role, AB_SUB, 0);
		tw += P(6);
	}
	int32_t hb = ab_baseline(f, it, LH14);
	ab_text(f, P(11) + tw, hb, m->state[0] ? m->state : "actif", AB_SUB, 0);
	if (m->has_pos)
		ab_text(f, P(209) - ab_text_width(f, m->age, 0), hb, m->age, AB_SUB, 0);
	int32_t ln2 = ib - LH14;
	if (m->has_pos) {
		int32_t gap = (ib - it - P(102.6)) / 3;
		int32_t y = it + P(17) + gap + P(3);
		ab_text(fbig, P(10), ab_baseline(fbig, y + P(2), P(42)), m->dist, AB_TX, -P(1));
		int d = ab_dir_index(m->dir);
		if (d >= 0)
			abf_arrow(P(170), y + P(22), P(26), d, AB_GREEN);
		char t[24];
		snprintf(t, sizeof t, "direction %s", m->dir);
		int32_t y2 = y + P(44) + gap + P(2);
		ab_text(f, P(11), ab_baseline(f, y2, LH14), t, AB_TX, 0);
	} else {
		int32_t gap = (ib - it - P(56)) / 2;
		ab_text(fb, P(11), ab_baseline(fb, it + P(17) + gap, ABF_LH16), "Sans position", AB_TX, 0);
	}
	// .ln2: "Sur" and the cards, filled
	int32_t x = ab_text(f, P(11), ab_baseline(f, ln2, LH14), "Sur ", AB_SUB, 0);
	if (!m->cards[0])
		ab_text(f, x, ab_baseline(f, ln2, LH14), "aucun canal", AB_SUB, 0);
	for (const char *c = m->cards; *c; c++) {
		abf_chip(x, ln2, P(16), f, *c, true, P(1));
		x += P(20);
	}
	// .note2: the note centered in its box
	int32_t ny = cy + ch + P(5), nh = P(286) - ny;
	ab_box(P(4), ny, P(212), nh, 3, 1, AB_LN, AB_BG, false);
	int32_t tt = ny + P(4) + ab_center(nh - P(8) - LH14 * lines);
	abf_wrap(f, P(10), tt, P(200), LH14, NOTE, AB_SUB, true);
	ab_bar_item_t b[2] = { { "PTT", "Parler", 0, false }, { "#", "Message", 0, false } };
	ab_bar(b, 2);
}
