// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The apps' grid as the simulator draws it (apps()), from the focus alone
#include "ab_ds.h"

#define P(n)		AB_PX(n)
#define LH14		2150
#define LH16		2457

static const char *const apps[8][2] = {
	{ "Texte", "Messages" }, { "Equipe", "Positions" }, { "Scope", "La bande" }, { "Copy", "Fréq+CTCSS" },
	{ "Partage", "Par radio" }, { "Radio FM", "Musique" }, { "Réglages", "Généraux" }, { "Listes", "Canaux" },
};

// .apps: padding 5px 4px, 2 columns 4 px apart; .ap: 104 x 60, 1 px border radius 3, padding 4px 6px, its name 16 px
// bold, what it does in --sub under it, its number in --dim at the top right; the selected one framed in green
void ab_apps_draw(uint8_t focus)
{
	gfx_clear(AB_BG);
	ab_title("APPS");
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	for (int i = 0; i < 8; i++) {
		int32_t x = P(4) + P(108) * (i % 2), y = P(29) + P(64) * (i / 2);
		bool s = i == focus;
		ab_box(x, y, P(104), P(60), 3, 1, s ? ab_sel_frame(AB_CTX_APPS) : AB_LN, s ? ab_sel_fill(AB_CTX_APPS) : AB_SUR,
		       true);
		int32_t top = y + P(1) + P(4);
		char n[2] = { (char)('1' + i), 0 };
		ab_text(f, x + P(97) - ab_text_width(f, n, 0), ab_baseline(f, top, LH14), n, AB_DIM, 0);
		ab_text(fb, x + P(7), ab_baseline(fb, top, LH16), apps[i][0], AB_TX, 0);
		ab_text(f, x + P(7), ab_baseline(f, top + LH16, LH14), apps[i][1], AB_SUB, 0);
	}
	ab_bar_item_t it[2] = { { "1-8", "Ouvrir", 0, false }, { "⌂", "Retour", 0, true } };
	ab_bar(it, 2);
}

