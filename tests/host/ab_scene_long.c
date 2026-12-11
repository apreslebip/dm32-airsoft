// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scenes with long real-world texts (tools/apreslebip_check.py): what passes a box is cut with an ellipsis, wraps in
// it, or leaves out a frequency's small last digits, never drawn past its edge
#include <string.h>
#include "ab_ds.h"
#include "ab_tiles.h"

void set(char *d, const char *s);

// SIM tiles_long {"v": "tiles", "sel": 3, "_js": "LISTS[0].n='All channels';CH[0].n='Simplex 146.52';CH[0].f='146.525';CH[0].m='FM'"}
void abs_tiles_long(void)
{
	static ab_tiles_t m;
	static const char *const t[7][3] = { { "Canal", "CH 01", "" }, { "Puiss.", "Moyenne", "" },
					     { "Tons", "CT OFF", "" }, { "Nom", "Simplex 146.52", "" },
					     { "Fréq.", "146.525", "00" }, { "Mode", "FM", "" }, { "Son PTT", "Oui", "" } };
	memset(&m, 0, sizeof m);
	m.card = 'A';
	set(m.head, "All channels · FM");
	set(m.name, "Simplex 146.52");
	set(m.freq, "146.525");
	set(m.freq_sub, "00");
	for (int i = 0; i < 7; i++) {
		set(m.t[i].label, t[i][0]);
		set(m.t[i].value, t[i][1]);
		set(m.t[i].vsub, t[i][2]);
	}
	m.n = 7;
	m.sel = 3;
	set(m.hint, "Nom du canal");
	ab_tiles_draw(&m);
}

// SIM toast_long {"v": "apps", "sel": 2, "toast": "Pas encore sur la radio · Molette pour changer la valeur de ce réglage"}
void abs_toast_long(void)
{
	ab_apps_draw(2);
	ab_toast("Pas encore sur la radio", "Molette pour changer la valeur de ce réglage", AB_CTX_APPS, false);
}

// SIM toast_wrap {"v": "apps", "sel": 2, "toast": "Enregistré · Le canal Simplex 146.52 de la liste All channels est maintenant à jour"}
void abs_toast_wrap(void)
{
	ab_apps_draw(2);
	ab_toast("Enregistré", "Le canal Simplex 146.52 de la liste All channels est maintenant à jour", AB_CTX_APPS,
		 false);
}
