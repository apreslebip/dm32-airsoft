// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Equipe and Fiche as the simulator draws them (equipe(), fiche()): the team's rows, the role's tag, the name over the
// cards and the age of the position, the distance and direction on the right; one player's card (where they are
// heard, their role, their name large), its position block (the distance large with the arrow, the direction, the
// age; with a message received from them, the direction moves up to the block's header and the message closes it, in
// quotes), and the note under it
#include <stdio.h>
#include <string.h>
#include "ab_equipe.h"
#include "ab_ident.h"

#define P(n)		AB_PX(n)

int ab_dir_index(const char *dir)
{
	static const char *const d[8] = { "N", "NE", "E", "SE", "S", "SO", "O", "NO" };
	for (int i = 0; i < 8; i++)
		if (strcmp(dir, d[i]) == 0)
			return i;
	return -1;
}

// The baseline of text whose glyphs' box (the font's ascent and descent) starts at top
static int32_t tb(const ab_font_t *f, int32_t top)
{
	return ab_baseline(f, top, AB_U(f->asc + f->desc));
}

// .tg / .rtg: the role in a box at least 40 wide, 17 high, a 1 px border in --sub, radius 2; its text's box at ttop
static void tag(int32_t x, int32_t top, int32_t ttop, const char *role, color_t bg)
{
	const ab_font_t *f = &ab_font_r14;
	int32_t tw = ab_text_width(f, role, 0), w = tw + P(6);
	if (w < P(40))
		w = P(40);
	ab_box(x, top, w, P(17), 2, 1, AB_SUB, bg, false);
	ab_text(f, x + ab_center(w - tw), tb(f, ttop), role, AB_SUB, 0);
}

static int32_t tag_w(const char *role)
{
	int32_t w = ab_text_width(&ab_font_r14, role, 0) + P(6);
	return w < P(40) ? P(40) : w;
}

// .row (46 px): the tag, the name over .sl (the cards filled, the age), the place on the right
// the selection's frame inside the rule (an inset shadow stops at the border); the last row has no rule, so its
// content sits half a pixel lower, as Chrome lays it out
static void mate_row(const ab_mate_row_t *m, int32_t y, bool sel, bool last)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	if (sel)
		ab_box(0, y, P(220), last ? P(46) : P(45), 3, 1, ab_sel_frame(AB_CTX_APPS), ab_sel_fill(AB_CTX_APPS), true);
	if (last)
		y += P(0.5);
	else
		ab_fill(0, y + P(45), P(220), P(1), AB_LN);
	if (m->role[0])
		tag(P(5), y + P(4.5), y + P(3.5), m->role, sel ? ab_sel_fill(AB_CTX_APPS) : AB_BG);
	ab_text_fit(fb, P(50), tb(fb, y + P(2)), m->name, m->has_pos && !m->old ? AB_TX : AB_DIM, 0, P(215));
	int32_t sl = y + P(25), base = tb(f, sl), x = P(50);
	for (const char *c = m->cards; *c; c++) {
		abf_chip(x, sl, P(16), f, *c, true, P(2));
		x += P(19);
	}
	if (!m->cards[0])
		x = ab_text(f, x, base, "aucun canal", AB_DIM, 0);
	char t[24];
	if (m->has_pos) {
		snprintf(t, sizeof t, " %s", m->age);
		ab_text(f, x, base, t, AB_SUB, 0);
		snprintf(t, sizeof t, "%s %s", m->dist, m->dir);
		ab_text(f, P(215) - ab_text_width(f, t, 0), base, t, m->old ? AB_DIM : sel ? AB_TX : AB_SUB, 0);
	} else {
		ab_text(f, P(215) - ab_text_width(f, "—", 0), base, "—", AB_DIM, 0);
	}
}

void ab_equipe_draw(const ab_equipe_t *e)
{
	gfx_clear(AB_BG);
	ab_title("EQUIPE");
	ab_sub(P(24), e->sub, 0, "");
	for (int i = 0; i < e->n && i < AB_EQUIPE_MAX; i++)
		mate_row(&e->m[i], P(46) + P(46) * i, i == e->sel, i == e->n - 1);
	ab_bar_item_t it[1] = { { "OK", "Fiche", 0, false } };
	ab_bar(it, 1);
}

static const char NOTE[] = "La flèche suit la carte, pas vous";

// "120 m" as the Fiche writes it: "120m"
static void nospace(char *d, size_t n, const char *s)
{
	size_t j = 0;
	for (; *s && j + 1 < n; s++)
		if (*s != ' ')
			d[j++] = *s;
	d[j] = 0;
}

void ab_fiche_draw(const ab_mate_row_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16, *fbig = &ab_font_b40;
	gfx_clear(AB_BG);
	ab_title("JOUEUR");
	// .card.idc.fic: 4, 30, 212 wide, padding 8 6 10, its two groups 10 apart; its height theirs
	int32_t bottom = m->has_pos ? P(244) : P(130.594 + 16.797 + 2 + 22.8 + 10 + 1);
	ab_box(P(4), P(30), P(212), bottom - P(30), 3, 1, AB_LN, AB_SUR, true);
	// the first group: "Sur" and the cards, the role's tag on the right; the name; the role in full, green
	int32_t x = ab_text(f, P(11), tb(f, P(39)), "Sur ", AB_SUB, 0);
	if (!m->cards[0])
		ab_text(f, x, tb(f, P(39)), "aucun canal", AB_DIM, 0);
	for (const char *c = m->cards; *c; c++) {
		abf_chip(x, P(39), P(16), f, *c, true, P(2));
		x += P(20);
	}
	int r = ab_role_find(m->role);
	if (m->role[0])
		tag(P(209) - tag_w(m->role), P(39.391), P(38.391), m->role, AB_SUR);
	ab_text_fit(fbig, P(10), tb(fbig, P(52.797)), m->name, AB_TX, -P(1), P(203));
	if (r >= 0)
		ab_text(f, P(11), tb(f, P(102.797)), ab_roles[r].name, AB_GREEN, 0);
	// the second group: "Position", then the distance and the arrow, the direction, the age; or "Sans position"
	ab_text(f, P(11), tb(f, P(129.594)), "Position", AB_SUB, 0);
	if (!m->has_pos) {
		ab_text(fb, P(11), tb(fb, P(130.594 + 16.797 + 2 + 0.9)), "Sans position", AB_TX, 0);
	} else {
		char t[32], v[16];
		nospace(v, sizeof v, m->dist);
		ab_text(fbig, P(10), tb(fbig, P(145.391)), v, AB_TX, -P(1));
		int d = ab_dir_index(m->dir);
		if (d >= 0)
			ab_dir_arrow(P(178), P(153.391), P(36), d, AB_GREEN);
		snprintf(t, sizeof t, "direction %s", m->dir);
		int32_t y = P(195.391);
		if (m->msg[0])
			ab_text(f, P(209) - ab_text_width(f, t, 0), tb(f, P(129.594)), t, AB_SUB, 0);
		else {
			ab_text(f, P(11), tb(f, y), t, AB_SUB, 0);
			y = P(215.188);
		}
		// seconds as "12s", minutes as "4 min" (the simulator's AGE)
		if (strstr(m->age, "min") != NULL)
			snprintf(v, sizeof v, "%s", m->age);
		else
			nospace(v, sizeof v, m->age);
		snprintf(t, sizeof t, "Dernière maj %s", v);
		ab_text(f, P(11), tb(f, y), t, AB_SUB, 0);
		if (m->msg[0]) {
			char q[AB_TEXT_MAX * 2 + 8];
			snprintf(q, sizeof q, "« %s »", m->msg);
			ab_text_fit(f, P(11), tb(f, P(215.188)), q, AB_TX, 0, P(209));
		}
		// .fnote: 4 under the card, 6 from the sides, 18 px lines
		abf_wrap(f, P(6), P(247.984), P(208), P(18), NOTE, AB_SUB, true);
	}
	ab_bar_item_t b[2] = { { "PTT", "Parler", 0, false }, { "#", "Message", 0, true } };
	ab_bar(b, 2);
}
