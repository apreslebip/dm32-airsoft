// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scenes of Listes for tools/apreslebip_check.py (see ab_scene_base.c)
#include <string.h>
#include "ab_listes.h"

void set(char *d, const char *s);

// SIM listes {"v": "listes", "sel": 1}
void abs_listes(void)
{
	static ab_listes_t m;
	static const char *const n[5][2] = { { "Notes", "1" }, { "Toutes", "11" }, { "TACFOR RDS", "2" },
					     { "Harmattan", "6" }, { "Domi", "3" } };
	memset(&m, 0, sizeof m);
	m.card = 'A';
	m.n = 5;
	m.sel = 1;
	for (int i = 0; i < 5; i++) {
		set(m.name[i], n[i][0]);
		set(m.count[i], n[i][1]);
	}
	ab_listes_draw(&m);
}
