// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Listes (OK held on Home, the Listes app) as the simulator draws it (listes()): the title, "Choisir la liste de [A]",
// then a row a list (Notes, Toutes, then the radio's zones) with its channel count
#include "ab_listes.h"

#define P(n)		AB_PX(n)

void ab_listes_draw(const ab_listes_t *m)
{
	gfx_clear(AB_BG);
	ab_title("LISTES");
	ab_sub(P(24), "Choisir la liste de ", m->card, "");
	int32_t top[AB_LISTES_MAX], h[AB_LISTES_MAX];
	ab_rows(m->n, P(46), P(286), P(34), top, h);
	for (int i = 0; i < m->n; i++)
		ab_row(top[i], h[i], m->name[i], m->count[i], i == m->sel, AB_CTX_A, i == m->n - 1);
	ab_bar_item_t it[1] = { { "⌂", "Retour", 0, true } };
	ab_bar(it, 1);
}
