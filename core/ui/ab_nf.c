// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Nouvelle fréq. as the simulator draws it (nf()): 1 the frequency typed, 2 listen or save, 3 the name, 6 the mode,
// 4 the CTCSS (FM) or 7 the color code and 8 the timeslot (DMR), 5 the lists to save it in. Blue for card A, amber
// for B
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ab_nf.h"

#define P(n)		AB_PX(n)
#define LH14		ABF_LH14

static uint32_t hz_of(const char *d)
{
	return (uint32_t)strtoul(d, NULL, 10) * 1000u;
}

// "446.093" from the digits (fmt)
static void fmt(const char *d, char out[12])
{
	snprintf(out, 12, "%.3s.%s", d, strlen(d) > 3 ? d + 3 : "");
}

static int32_t center_text(const ab_font_t *f, int32_t top, int32_t lh, const char *s, color_t c)
{
	return ab_text(f, ab_center(P(220) - ab_text_width(f, s, 0)), ab_baseline(f, top, lh), s, c, 0);
}

// Step 1's digits: those typed, "_" for the rest (the next one in the card's color), the dot after three, and the
// small "00"
static void digits(const ab_nf_t *m, color_t k)
{
	const ab_font_t *fbig = &ab_font_b40, *f = &ab_font_r14;
	int32_t cw = ab_text_width(fbig, "0", -P(1));
	int32_t w = cw * 7 + P(1) + ab_text_width(f, "00", 0);
	int32_t x = ab_center(P(220) - w), base = ab_baseline(fbig, P(143.64), P(48));
	size_t n = strlen(m->d);
	for (size_t i = 0; i < 6; i++) {
		if (i == 3)
			x = ab_text(fbig, x, base, ".", AB_TX, -P(1));
		char s[2] = { i < n ? m->d[i] : '_', 0 };
		x = ab_text(fbig, x, base, s, i < n ? AB_TX : i == n ? k : AB_DIM, -P(1));
	}
	ab_text(f, x + P(1), base, "00", AB_SUB, 0);
}

// .card.on .big.nmf (CARD() in .nmw: margin 4px 4px 0, height 73.8): .hd 5 px in with its filled letter, the name
// (letter-spacing -1px, overflow hidden at 203) and .cur, 3 x 36 px 3 px after it. A name too long for the card shows
// its end, so the cursor stays in sight
int32_t ab_name_card(int32_t y, char card, const char *head, const char *name)
{
	const ab_font_t *f = &ab_font_r14, *fbig = &ab_font_b40;
	color_t k = abf_card_color(card);
	int32_t top = y + P(4), hd = top + P(5), lt = hd + P(19.797);
	ab_box(P(4), top, P(212), P(73.797), 3, 1, k, AB_SUR, true);
	abf_chip(P(11), hd, P(16), f, card, true, P(2));
	if (head[0])
		ab_text(f, P(31), ab_baseline(f, hd + P(0.6), LH14), head, AB_SUB, 0);
	const char *s = name;
	while (*s && ab_text_width(fbig, s, -P(1)) > P(190)) {
		s++;
		while (((uint8_t)*s & 0xC0u) == 0x80u)	// a whole character at a time (UTF-8)
			s++;
	}
	int32_t x = ab_text(fbig, P(10), ab_baseline(fbig, lt, P(42)), s, AB_TX, -P(1));
	ab_fill(x + P(3), lt + P(3), P(3), P(36), k);
	return top + P(73.797);
}

// .hint (padding 3px 5px) .kp: a grid of three columns 210 px wide, their gaps equal (5, 72.2, 147.8)
void ab_keypad(int32_t top, bool erase)
{
	const ab_font_t *f = &ab_font_r14;
	static const char *const kp[9] = { "2 ABC", "3 DEF", "4 GHI", "5 JKL", "6 MNO", "7 PQRS", "8 TUV", "9 WXYZ",
					   "0 espace" };
	static const int32_t cx[3] = { P(5), P(72.19), P(147.78) };
	int32_t y = top + P(3);
	for (int i = 0; i < 9; i++)
		ab_text(f, cx[i % 3], ab_baseline(f, y + ABF_LH_HINT * (i / 3), ABF_LH_HINT), kp[i], AB_SUB, 0);
	if (erase)
		ab_text(f, P(5), ab_baseline(f, y + ABF_LH_HINT * 4, ABF_LH_HINT), "* effacer", AB_SUB, 0);
}

// .bt: a choice in a box, its words over a line, the key that picks it on the right
static void bt(int32_t y, bool sel, color_t k, const char *title, const char *line, const char *key)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	ab_box(P(4), y, P(212), P(56), 4, 1, sel ? k : AB_LN, AB_SUR, true);
	int32_t tt = y + P(9.4);
	size_t n = strlen(title);
	if (n >= 2 && title[n - 2] == ' ' && (title[n - 1] == 'A' || title[n - 1] == 'B')) {
		// "Ecouter sur A": the letter as a chip (.bt .lt: 14 px)
		char head[AB_TEXT_MAX];
		snprintf(head, sizeof head, "%.*s", (int)(n - 1), title);
		int32_t cx = ab_text(fb, P(13), ab_baseline(fb, tt, P(18.4)), head, AB_TX, 0);
		abf_chip(cx, tt + P(1), P(16), f, title[n - 1], false, P(1));
	} else {
		ab_text(fb, P(13), ab_baseline(fb, tt, P(18.4)), title, AB_TX, 0);
	}
	ab_text(f, P(13), ab_baseline(f, y + P(29.8), LH14), line, AB_SUB, 0);
	ab_text(f, P(190.2), ab_baseline(f, y + P(19.6), LH14), key, AB_TX, 0);
}

static void checkbox(int32_t x, int32_t top, bool on, color_t ring)
{
	if (on) {
		ab_box(x, top, P(11), P(11), 2, 1, AB_TX, AB_TX, true);
		ab_fill(x + P(1), top + P(1), P(9), P(9), ring);	// box-shadow: inset 0 0 0 2px, the row's color
		ab_fill(x + P(3), top + P(3), P(5), P(5), AB_TX);
	} else {
		ab_box(x, top, P(11), P(11), 2, 1, AB_TX, AB_BG, false);
	}
}

void ab_nf_draw(const ab_nf_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16, *fbig = &ab_font_b40;
	bool b = m->card == 'B';
	color_t k = b ? AB_AMBER : AB_BLUE;
	char t[48], fq[12], main[12], sub[4];
	gfx_clear(AB_BG);
	ab_title("NOUVELLE FREQ.");
	// the steps in the order they come (ORD)
	static const uint8_t ord_fm[6] = { 1, 2, 3, 6, 4, 5 }, ord_dmr[7] = { 1, 2, 3, 6, 7, 8, 5 };
	const uint8_t *ord = m->dmr ? ord_dmr : ord_fm;
	unsigned no = m->dmr ? 7u : 6u, at = 1;
	for (unsigned i = 0; i < no; i++)
		if (ord[i] == m->step)
			at = i + 1u;
	snprintf(t, sizeof t, "Etape %u sur %u", at, no);
	ab_sub(P(24), t, 0, "");
	fmt(m->d, fq);
	abf_fq(hz_of(m->d), main, sub);
	if (m->step != 1 && m->step != 5) {
		const char *l[2] = { "Fréq. :", "Nom :" }, *v[2] = { main, m->name[0] ? m->name : fq };
		const char *s[2] = { sub, NULL };
		abf_sum(P(46), m->step == 2 || m->step == 3 ? 1 : 2, l, v, s);
	}
	if (m->step == 1) {
		center_text(f, P(116.84), LH14, "Fréquence ?", AB_TX);
		digits(m, k);
		center_text(f, P(198.64), ABF_LH_HINT, "6 chiffres, en MHz", AB_SUB);
		ab_bar_item_t it[2] = { { "*", "Effacer", 0, false }, { "⌂", "Annuler", 0, true } };
		ab_bar(it, 2);
	} else if (m->step == 2) {
		ab_text(f, P(6), ab_baseline(f, P(142.2), LH14), "Que faire ?", AB_TX, 0);
		snprintf(t, sizeof t, "Ecouter sur %c", b ? 'B' : 'A');
		bt(P(165), m->sel == 0, k, t, "Sans l'enregistrer", "P1");
		bt(P(225), m->sel == 1, k, "Enregistrer", "Dans une liste", "P2");
		ab_bar_item_t it[1] = { { "⌂", "Retour", 0, true } };
		ab_bar(it, 1);
	} else if (m->step == 6 || m->step == 8) {
		// two choices, P1 or P2 at once: the mode, or the timeslot
		bool mode = m->step == 6;
		ab_text(f, P(6), ab_baseline(f, P(142.2), LH14), mode ? "Mode ?" : "Intervalle ?", AB_TX, 0);
		bt(P(165), m->sel == 0, k, mode ? "FM" : "Intervalle 1", mode ? "Analogique, CTCSS" : "TS1", "P1");
		bt(P(225), m->sel == 1, k, mode ? "DMR" : "Intervalle 2", mode ? "Numérique" : "TS2", "P2");
		ab_bar_item_t it[1] = { { "⌂", "Retour", 0, true } };
		ab_bar(it, 1);
	} else if (m->step == 7) {
		center_text(f, P(126.84), LH14, "Code couleur ?", AB_TX);
		snprintf(t, sizeof t, "%u", (unsigned)m->cc);
		ab_text(fbig, ab_center(P(220) - ab_text_width(fbig, t, -P(1))), ab_baseline(fbig, P(153.64), P(48)), t,
			AB_TX, -P(1));
		center_text(f, P(208.64), ABF_LH_HINT, "0 à 15 · ◎ ou chiffres", AB_SUB);
		ab_bar_item_t it[2] = { { "◎", "Changer", 0, false }, { "⌂", "Retour", 0, true } };
		ab_bar(it, 2);
	} else if (m->step == 3) {
		ab_keypad(ab_name_card(P(69.797), m->card, "Nom ?", m->name), false);
		ab_bar_item_t it[1] = { { "*", "Effacer", 0, false } };
		ab_bar(it, 1);
	} else if (m->step == 4) {
		center_text(f, P(126.84), LH14, "CTCSS ?", AB_TX);
		const char *ct = m->ct[0] ? m->ct : "OFF";
		ab_text(fbig, ab_center(P(220) - ab_text_width(fbig, ct, -P(1))), ab_baseline(fbig, P(153.64), P(48)), ct,
			AB_TX, -P(1));
		center_text(f, P(208.64), ABF_LH_HINT, "885 = 88.5 · 0 = aucun", AB_SUB);
		ab_bar_item_t it[1] = { { "*", "Effacer", 0, false } };
		ab_bar(it, 1);
	} else {
		// .one: the frequency, its name and CTCSS on one line
		int32_t base = ab_baseline(f, P(50), LH14);
		int32_t x = abf_freq(f, P(5), base, main, sub, AB_SUB);
		if (m->dmr)
			snprintf(t, sizeof t, " · %s · CC %u · INT %u", m->name[0] ? m->name : fq, (unsigned)m->cc,
				 (unsigned)m->ts);
		else
			snprintf(t, sizeof t, " · %s · %s", m->name[0] ? m->name : fq, m->ct[0] ? m->ct : "OFF");
		ab_text(f, x, base, t, AB_SUB, 0);
		ab_fill(0, P(70.8), P(220), P(1), AB_LN);
		ab_text(f, P(5), ab_baseline(f, P(75.8), LH14), "Dans quelles listes ?", AB_TX, 0);
		int n = m->nl + 1;
		int32_t top[AB_NF_LISTS + 1], h[AB_NF_LISTS + 1];
		ab_rows(n, P(94.6), P(286), P(34), top, h);
		for (int i = 0; i < n; i++) {
			bool save = i == m->nl, sel = m->sel == i;
			int32_t lb = abf_lr(top[i], h[i], sel, save ? AB_CTX_APPS : b ? AB_CTX_B : AB_CTX_A, i == n - 1);
			if (save) {
				int32_t x2 = ab_text(fb, P(6), lb, "Enregistrer ", AB_TX, 0);
				abf_chevron(fb, x2, lb, AB_TX);
			} else {
				int32_t inner = h[i] - P(1);
				checkbox(P(6), top[i] + ab_center(inner - P(19)) + P(5), m->on[i], sel ? k : AB_BG);
				ab_text_fit(fb, P(22.6), lb, m->list[i], AB_TX, 0, P(214));
			}
		}
		ab_bar_item_t it[2] = { { "OK", m->sel == m->nl ? "Enregistrer" : "Cocher", 0, false },
					{ "⌂", "Retour", 0, true } };
		ab_bar(it, 2);
	}
}
