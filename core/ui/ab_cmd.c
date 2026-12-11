// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Position au commandement, La position part par, Identité and its Nom as the simulator draws them (cmd(), cmdc(),
// identite(), nom() for nmFor 'me')
#include <stdio.h>
#include <string.h>
#include "ab_cmd.h"
#include "ab_field.h"
#include "ab_nf.h"

#define P(n)		AB_PX(n)

static int32_t tb(const ab_font_t *f, int32_t top)
{
	return ab_baseline(f, top, AB_U(f->asc + f->desc));
}

// .hint: 14 px lines 17.5 apart, 5 from the sides; top is its first line's
static void hint(int32_t top, const char *s)
{
	abf_wrap(&ab_font_r14, P(5), top, P(210), P(17.5), s, AB_SUB, true);
}

// .lr (46 px): selected, the context's fill and frame inside its rule; the last has no rule (its content half a
// pixel lower)
static void lr(int32_t y, bool sel, bool last)
{
	if (sel)
		ab_box(0, y, P(220), last ? P(46) : P(45), 3, 1, ab_sel_frame(AB_CTX_APPS), ab_sel_fill(AB_CTX_APPS), true);
	if (!last)
		ab_fill(0, y + P(45), P(220), P(1), AB_LN);
}

void ab_cmd_draw(const ab_cmd_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	gfx_clear(AB_BG);
	ab_title("POSITION AU COMMANDEMENT");
	// .cmdh: the state at a glance, its left edge 3 px in its color
	color_t c = m->state == AB_CMD_SENT ? AB_GREEN : m->state == AB_CMD_OFF ? AB_DIM : AB_AMBER;
	ab_box(P(4), P(30), P(212), P(52), 3, 1, AB_LN, AB_SUR, true);
	ab_box_c(P(4), P(30), P(3), P(52), 3, 0, c, c, true, AB_TL | AB_BL);
	int32_t x = P(15);
	if (m->state != AB_CMD_OFF) {
		ab_gps_mark(P(15), P(46.984), P(18), c);
		x = P(41);
	}
	static const char *const title[4] = { "Envoi coupé", "Position envoyée", "Pas de GPS", "Pas envoyée" };
	const char *line = m->state == AB_CMD_OFF ? "La position reste sur la radio" :
			   m->state == AB_CMD_NOFIX ? "Se mettre à découvert" : m->when;
	ab_text(fb, x, tb(fb, P(37)), title[m->state], m->state == AB_CMD_OFF ? AB_SUB : c, 0);
	ab_text_fit(f, x, tb(f, P(56.188)), line, AB_SUB, 0, P(207));
	// the three rows
	static const char *const label[3] = { "Partager", "Envoyer par", "Rythme" };
	for (int i = 0; i < 3; i++) {
		int32_t y = P(85.984) + P(46) * i;
		bool sel = i == m->sel;
		lr(y, sel, i == 2);
		if (i == 2)
			y += P(0.5);
		ab_text(fb, P(6), tb(fb, y + P(12)), label[i], AB_TX, 0);
		// the value's line box grows with the card's letter: half a pixel lower
		int32_t base = tb(f, y + (i == 1 ? P(13.594) : P(13.094))), r = P(214);
		color_t vc = sel ? AB_TX : AB_SUB;
		if (i == 1) {
			char t[AB_TEXT_MAX + 2];
			snprintf(t, sizeof t, " %s", m->chan);
			int32_t tw = ab_text_width(f, t, 0);
			abf_chip(r - tw - P(20), y + P(13.594), P(16), f, m->card, true, P(2));
			ab_text(f, r - tw, base, t, vc, 0);
		} else {
			const char *v = i == 0 ? (m->on ? "Oui" : "Non") : ab_rate_names[m->rate % AB_RATES];
			ab_text(f, r - ab_text_width(f, v, 0), base, v, vc, 0);
		}
	}
	const char *h = m->sel == 0 ? "Envoie la position GPS au PC de commandement" :
			m->sel == 1 ? "A ou B, sur un canal DMR" :
			m->rate == AB_RATE_PTT ? "Seulement quand on parle" : "Et dès 15 m de déplacement";
	hint(P(226.984), h);
	ab_bar_item_t it[2] = { { "◎", "Changer", 0, false }, { "⌂", "Retour", 0, true } };
	ab_bar(it, 2);
}

// One card of the choice (.cmcs .card): 125 high from y, its content centered; a card on FM drawn at half opacity
static void cmdc_card(int32_t y, char letter, const ab_cmdc_card_t *k, bool sel, bool cur)
{
	const ab_font_t *f = &ab_font_r14, *fbig = &ab_font_b40;
	bool dim = !k->dmr;
#define C(col)	(dim ? ab_mix16(col, AB_BG, 8) : (col))
	color_t edge = sel ? (letter == 'B' ? AB_AMBER : AB_BLUE) : AB_LN;
	ab_box(P(4), y, P(212), P(125), 3, 1, C(edge), C(AB_SUR), true);
	color_t lc = C(letter == 'B' ? AB_AMBER : AB_BLUE);
	ab_box(P(11), y + P(9.203), P(16), P(16), 2, 1, lc, lc, true);
	char s[2] = { letter, 0 };
	ab_text(f, P(11) + ab_center(P(16) - ab_text_width(f, s, 0)), tb(f, y + P(9.203)), s, C(AB_BFG), 0);
	ab_text_fit(f, P(31), tb(f, y + P(9.203)), k->list, C(AB_SUB), 0, P(135));
	if (cur)
		ab_text(f, P(209) - ab_text_width(f, "actuelle", 0), tb(f, y + P(8.203)), "actuelle", C(AB_SUB), 0);
	ab_text_fit(fbig, P(10), tb(fbig, y + P(23)), k->name, C(AB_TX), -P(1), P(203));
	int32_t b = tb(f, y + P(72));
	if (k->dmr) {
		int32_t x = ab_text(f, P(11), b, k->priv ? "Privé" : "Public", AB_SUB, 0);
		ab_text_fit(f, x, b, k->to, AB_TX, 0, P(209));
	} else {
		ab_text(f, P(11), b, "FM : pas de données", C(AB_TX), 0);
	}
	char fm[12], fs[4];
	abf_fq(k->hz, fm, fs);
	b = tb(f, y + P(94.797));
	int32_t x = ab_text(f, P(11), b, fm, C(AB_TX), 0);
	x = ab_text(f, x + P(1), b, fs, C(AB_SUB), 0);
	ab_text(f, x + P(12), b, k->dmr ? "DMR" : "FM", C(AB_TX), 0);
#undef C
}

void ab_cmdc_draw(const ab_cmdc_t *m)
{
	gfx_clear(AB_BG);
	ab_title("LA POSITION PART PAR");
	cmdc_card(P(28), 'A', &m->c[0], m->sel == 0, m->cur == 'A');
	cmdc_card(P(157), 'B', &m->c[1], m->sel == 1, m->cur == 'B');
	ab_bar_item_t it[1] = { { "⌂", "Retour", 0, true } };
	ab_bar(it, 1);
}

void ab_identite_draw(const ab_identite_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fbig = &ab_font_b40;
	gfx_clear(AB_BG);
	ab_title("IDENTITE");
	// .card.idc: the radio as the others see it, its frame neutral; the name selected (.idsel), green and a pixel
	// wider outside (box-shadow 0 0 0 1px)
	bool nsel = m->sel == AB_IDENT_NAME;
	if (nsel)
		ab_box(P(3), P(29), P(214), P(94.594), 4, 0, AB_GREEN, AB_GREEN, true);
	ab_box(P(4), P(30), P(212), P(92.594), 3, 1, nsel ? AB_GREEN : AB_LN, AB_SUR, true);
	ab_text(f, P(11), tb(f, P(34)), m->id, AB_SUB, 0);
	// the role's tag against the right, as the Fiche's (.rtg: 40 wide at least, 17 high, --sub border)
	const char *rt = ab_roles[m->role % AB_ROLES].tag;
	int32_t tw = ab_text_width(f, rt, 0), w = tw + P(6) < P(40) ? P(40) : tw + P(6);
	ab_box(P(209) - w, P(35), w, P(17), 2, 1, AB_SUB, AB_SUR, false);
	ab_text(f, P(209) - w + ab_center(w - tw), tb(f, P(34)), rt, AB_SUB, 0);
	ab_text_fit(fbig, P(10), tb(fbig, P(47.797)), m->name, AB_TX, -P(1), P(203));
	ab_text(f, P(11), tb(f, P(97.797)), ab_roles[m->role % AB_ROLES].name, AB_GREEN, 0);
	// .rgrid: 4 x 2 tiles 50 x 46, 4 apart; the one selected filled green, the one kept outlined green
	for (int i = 0; i < AB_ROLES; i++) {
		int32_t x = P(4) + P(54) * (i % 4), y = P(128.594) + P(50) * (i / 4);
		bool on = i == m->sel, cur = i == m->role;
		color_t edge = on || cur ? AB_GREEN : AB_LN, fill = on ? AB_GREEN : AB_SUR;
		color_t tc = on ? AB_BFG : cur ? AB_GREEN : AB_SUB;
		ab_box(x, y, P(50), P(46), 3, 1, edge, fill, true);
		const char *t = ab_roles[i].tag;
		ab_text(f, x + ab_center(P(50) - ab_text_width(f, t, 0)), tb(f, y + P(13.594)), t, tc, 0);
	}
	hint(P(239.797), nsel ? "Le nom que les autres voient." : "Le rôle part avec la position, jusqu'à ATAK.");
	ab_bar_item_t it[2] = { { "◎", "Rôle", 0, false }, { "⌂", "Retour", 0, true } };
	if (nsel)
		it[0] = (ab_bar_item_t){ "OK", "Modifier", 0, false };
	ab_bar(it, 2);
}

void ab_idnom_draw(const char *name)
{
	const ab_font_t *fbig = &ab_font_b40;
	gfx_clear(AB_BG);
	ab_title("NOM");
	// .card.idc.idsel: 56 high, green, a pixel wider outside; .big.nmf a 42 px line from 37, the cursor 3 px after the
	// name (3 x 36, green); a name too wide shows its end
	ab_box(P(3), P(29), P(214), P(58), 4, 0, AB_GREEN, AB_GREEN, true);
	ab_box(P(4), P(30), P(212), P(56), 3, 1, AB_GREEN, AB_SUR, true);
	const char *s = name;
	while (*s && ab_text_width(fbig, s, -P(1)) > P(190)) {
		s++;
		while (((uint8_t)*s & 0xC0u) == 0x80u)	// a whole character at a time (UTF-8)
			s++;
	}
	int32_t x = ab_text(fbig, P(10), ab_baseline(fbig, P(37), P(42)), s, AB_TX, -P(1));
	ab_fill(x + P(3), P(40), P(3), P(36), AB_GREEN);
	ab_keypad(P(92), true);
	ab_bar_item_t it[1] = { { "⌂", "Annuler", 0, true } };
	ab_bar(it, 1);
}
