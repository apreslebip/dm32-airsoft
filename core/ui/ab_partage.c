// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Partage and Envoi as the simulator draws them (partage(), partage2(), partage3(), envoi()): what to send, to
// whom, the key that sends, then the sending with its red band and progress
#include <stdio.h>
#include "ab_partage.h"

#define P(n)		AB_PX(n)
#define LH14		ABF_LH14

static void back_bar(const char *label)
{
	ab_bar_item_t it[1] = { { "⌂", label, 0, true } };
	ab_bar(it, 1);
}

void ab_partage_draw(const ab_partage_t *m)
{
	gfx_clear(AB_BG);
	ab_title("PARTAGER");
	ab_sub(P(24), "Quoi ?", 0, "");
	int32_t top[AB_PARTAGE_MAX], h[AB_PARTAGE_MAX];
	ab_rows(m->n, P(46), P(286), P(34), top, h);
	for (int i = 0; i < m->n; i++)
		ab_row(top[i], h[i], m->name[i], m->count[i], i == m->sel, AB_CTX_APPS, i == m->n - 1);
	back_bar("Retour");
}

// .card (CARD()): its head (.hd: the letters filled, the list in --sub, the mode on the right), then two .ln2, the
// channel and what goes to it; .cmcs centers them in cards sharing what is left above the bar
static void way_card(int32_t y, int32_t h, color_t frame, const char *chips, const char *head, const char *mode,
		     const ab_partage_ch_t *ch, const char *line1, const char *line2)
{
	const ab_font_t *f = &ab_font_r14;
	ab_box(P(4), y, P(212), h, 3, 1, frame, AB_SUR, true);
	int32_t hd = y + P(5) + ab_center(h - P(12) - P(57.391));
	int32_t x = P(11);
	for (const char *c = chips; *c; c++) {
		abf_chip(x, hd, P(16), f, *c, true, P(2));
		x += P(20);
	}
	ab_text_fit(f, x, ab_baseline(f, hd + P(0.6), LH14), head, AB_SUB, 0, P(170));
	if (mode[0])
		ab_text(f, P(209) - ab_text_width(f, mode, 0), ab_baseline(f, hd - P(0.4), LH14), mode, AB_SUB, 0);
	int32_t l1 = ab_baseline(f, hd + P(20.797), LH14), l2 = ab_baseline(f, hd + P(40.594), LH14);
	if (ch != NULL && ch->name[0]) {
		char main[12], sub[4], t[AB_TEXT_MAX + 16];
		abf_fq(ch->hz, main, sub);
		snprintf(t, sizeof t, "%s · %s", ch->name, main);
		int32_t e = ab_text_fit(f, P(11), l1, t, AB_TX, 0, P(190));
		ab_text(f, e + P(1), l1, sub, AB_SUB, 0);
	} else {
		ab_text_fit(f, P(11), l1, line1, ch != NULL ? AB_SUB : AB_TX, 0, P(209));
	}
	ab_text_fit(f, P(11), l2, line2, AB_SUB, 0, P(209));
}

void ab_partage2_draw(const char *quoi, const ab_partage_ch_t *a, const ab_partage_ch_t *b, uint8_t sel)
{
	gfx_clear(AB_BG);
	ab_title("A QUI ?");
	const char *l[1] = { "Quoi :" }, *v[1] = { quoi };
	int32_t y = abf_sum(P(24), 1, l, v, NULL);
	int32_t h = (P(282) - y - 3 * P(4)) / 3;
	way_card(y + P(4), h, sel == 0 ? AB_BLUE : AB_LN, "A", a->list, a->mode, a, "Pas de canal A", "Tout le canal");
	way_card(y + P(4) + (h + P(4)), h, sel == 1 ? AB_AMBER : AB_LN, "B", b->name[0] ? b->list : "", b->mode, b,
		 "Pas de canal B", "Tout le canal");
	char both[2 * AB_TEXT_MAX + 4];
	snprintf(both, sizeof both, "%s%s%s", a->name, b->name[0] ? " + " : "", b->name);
	way_card(y + P(4) + 2 * (h + P(4)), h, sel == 2 ? AB_GREEN : AB_LN, "AB", "Les deux", "", NULL, both,
		 "Les deux canaux");
	back_bar("Retour");
}

void ab_partage3_draw(const char *quoi, const char *qui, const char *key)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	gfx_clear(AB_BG);
	ab_title("ENVOYER");
	const char *l[2] = { "Quoi :", "A qui :" }, *v[2] = { quoi, qui };
	abf_sum(P(24), 2, l, v, NULL);
	const char *msg = "Envoi d'environ 1 s";
	ab_text(fb, ab_center(P(220) - ab_text_width(fb, msg, 0)), ab_baseline(fb, P(127.7), ABF_LH16), msg, AB_SUB, 0);
	// .pttb: a red frame, "<key> pour envoyer" centered
	ab_box(P(4), P(216), P(212), P(64), 3, 1, AB_RED, AB_BG, false);
	const char *rest = "pour envoyer";
	int32_t kw = ab_text_width(f, key, 0), gap = ab_text_width(f, " ", 0) * 6 / 10;
	int32_t x = ab_center(P(220) - kw - gap - ab_text_width(f, rest, 0)), base = ab_baseline(f, P(239.6), LH14);
	x = ab_text(f, x, base, key, AB_RED, 0);
	ab_text(f, x + gap, base, rest, AB_TX, 0);
	ab_bar_item_t it[2] = { { key, "Envoyer", 0, false }, { "⌂", "Retour", 0, true } };
	ab_bar(it, 2);
}

void ab_envoi_draw(const char *quoi, const char *qui, const char *count, int permille, const char *hint)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	gfx_clear(AB_BG);
	ab_title("ENVOI");
	// .txh: the red band, its top corners round, white text
	color_t white = RGB565(0xFF, 0xFF, 0xFF);
	int32_t band = P(29), bh = P(4) + LH14;
	ab_box_c(P(4), band, P(212), bh, 3, 0, AB_RED, AB_RED, true, AB_TL | AB_TR);
	char t[48];
	snprintf(t, sizeof t, "ENVOI · %s", quoi);
	int32_t base = ab_baseline(f, band + P(2), LH14);
	ab_text_fit(f, P(10), base, t, white, 0, P(180));
	ab_text(f, P(210) - ab_text_width(f, "1 s", 0), base, "1 s", white, 0);
	// .card.tx: red frame, bottom corners round, a column spread between its padding (space-between): the name (19.2),
	// the count (.hint.c: 6 px of padding, 17.5 px line when it has text), the bar (8 px, 12 px margins), the step line (23.5)
	int32_t cy = band + bh, ch = P(286) - cy;
	ab_box_c(P(4), cy, P(212), ch, 3, 1, AB_RED, AB_SUR, true, AB_BL | AB_BR);
	int32_t it = cy + P(5), ib = cy + ch - P(7);
	abf_rich(fb, P(11), it, ABF_LH16, qui, AB_TX, true, P(4));
	int32_t hc = P(6) + (count[0] ? ABF_LH_HINT : 0);
	int32_t free = ib - it - ABF_LH16 - hc - P(32) - P(23.5);
	int32_t gap = free / 3, y = it + ABF_LH16 + gap;
	if (count[0])
		ab_text(f, ab_center(P(220) - ab_text_width(f, count, 0)), ab_baseline(f, y + P(3), ABF_LH_HINT), count, AB_SUB, 0);
	y += hc + gap;
	abf_prog(P(11), y + P(12), P(198), permille, AB_RED);
	ab_text(f, P(16), ab_baseline(f, ib - P(23.5) + P(3), ABF_LH_HINT), hint, AB_SUB, 0);
	back_bar("Arrêter");
}

// The UX figure: .box (margin 6px 4px 0, 1 px --ln, padding 5px 7px) from the title to the hint, its lines centered in
// it: the name (.mid, 16 px bold), then 14 px lines; .hint under it (padding 3px 5px, line-height 1.25), then the bar
void ab_recu_draw(const ab_recu_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	gfx_clear(AB_BG);
	ab_title("RECU PAR RADIO");
	int32_t by = P(24), bh = P(221);
	ab_box(P(4), by, P(212), bh, 3, 1, AB_LN, AB_SUR, true);
	int lines = 1 + m->rows + (m->more[0] ? 1 : 0);
	int32_t top = by + P(6) + ab_center(bh - P(12) - ABF_LH16 - lines * LH14);
	ab_text_fit(fb, P(12), ab_baseline(fb, top, ABF_LH16), m->name, AB_TX, 0, P(208));
	int32_t y = top + ABF_LH16;
	ab_text_fit(f, P(12), ab_baseline(f, y, LH14), m->count, AB_TX, 0, P(208));
	for (int i = 0; i < m->rows && i < 2; i++) {
		y += LH14;
		int32_t base = ab_baseline(f, y, LH14);
		if (m->hz[i] == 0) {
			ab_text_fit(f, P(12), base, m->row[i], AB_TX, 0, P(208));
			continue;
		}
		char main[12], sub[4], t[AB_TEXT_MAX + 2];
		abf_fq(m->hz[i], main, sub);
		snprintf(t, sizeof t, "%s ", m->row[i]);
		int32_t x = ab_text_fit(f, P(12), base, t, AB_TX, 0, P(208) - abf_freq_w(f, main, sub));
		abf_freq(f, x, base, main, sub, AB_TX);
	}
	if (m->more[0])
		ab_text_fit(f, P(12), ab_baseline(f, y + LH14, LH14), m->more, AB_TX, 0, P(208));
	abf_wrap(f, P(5), by + bh + P(3), P(210), ABF_LH_HINT, m->hint, AB_SUB, true);
	ab_bar_item_t it[2] = { { "P1", "Ajouter", 0, false }, { "⌂", "Ignorer", 0, true } };
	ab_bar(it, 2);
}
