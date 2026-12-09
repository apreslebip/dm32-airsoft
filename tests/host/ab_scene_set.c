// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scenes of the Réglages app and its pages for tools/apreslebip_check.py (see ab_scene_base.c)
#include <string.h>
#include "ab_set.h"

void set(char *d, const char *s);

// SIM set_reglages {"v": "reglages", "sel": 0}
void abs_set_reglages(void)
{
	static ab_reglages_t m;
	static const char *const v[AB_REGLAGES_ROWS] = { "4", "Off", "›", "›", "›", "›", "Français" };
	memset(&m, 0, sizeof m);
	for (int i = 0; i < AB_REGLAGES_ROWS; i++)
		set(m.value[i], v[i]);
	ab_reglages_draw(&m);
}

// SIM set_reglages_langue {"v": "reglages", "sel": 6}
void abs_set_reglages_langue(void)
{
	static ab_reglages_t m;
	static const char *const v[AB_REGLAGES_ROWS] = { "4", "Off", "›", "›", "›", "›", "Français" };
	memset(&m, 0, sizeof m);
	m.sel = 6;
	for (int i = 0; i < AB_REGLAGES_ROWS; i++)
		set(m.value[i], v[i]);
	ab_reglages_draw(&m);
}

// SIM set_squelch {"v": "squelch"}
void abs_set_squelch(void)
{
	ab_squelch_t m = { 4 };
	ab_squelch_draw(&m);
}

// SIM set_energie {"v": "energie", "sel": 2}
void abs_set_energie(void)
{
	static ab_energie_t m;
	static const char *const n[4][2] = { { "Off", "Toujours à l'écoute" }, { "1 · 100 ms", "Courtes pauses d'écoute" },
					     { "2 · 200 ms", "Bon compromis" }, { "3 · 300 ms", "Début d'appel coupé" } };
	memset(&m, 0, sizeof m);
	set(m.volts, "7.9 V");
	set(m.pct, "72 % · autonomie");
	set(m.note, "à mesurer");
	m.fill = 72;
	m.sel = 2;
	m.cur = 2;
	for (int i = 0; i < 4; i++) {
		set(m.name[i], n[i][0]);
		set(m.desc[i], n[i][1]);
	}
	ab_energie_draw(&m);
}

// SIM set_info {"v": "info", "infoT": "Identité", "infoX": "LEO · ID 2080001<br>Golf<br>Chargée avec la mission."}
void abs_set_info(void)
{
	static ab_info_t m;
	memset(&m, 0, sizeof m);
	set(m.title, "IDENTITE");
	set(m.text, "LEO · ID 2080001\nGolf\nChargée avec la mission.");
	ab_info_draw(&m);
}

// SIM set_affichage {"v": "affichage", "sel": 0}
void abs_set_affichage(void)
{
	ab_affichage_t m = { 0, 0, 7, 4 };
	ab_affichage_draw(&m);
}

// SIM set_affichage_bl {"v": "affichage", "sel": 1, "bl": 3, "thp": 2}
void abs_set_affichage_bl(void)
{
	ab_affichage_t m = { 1, 2, 3, 4 };
	ab_affichage_draw(&m);
}

// SIM set_touches {"v": "touches", "sel": 0}
void abs_set_touches(void)
{
	ab_touches_t m = { 0, 0, 0 };
	ab_touches_draw(&m);
}

// SIM set_touches_sk2 {"v": "touches", "sel": 7, "tk": "sk2"}
void abs_set_touches_sk2(void)
{
	ab_touches_t m = { 1, 7, 2 };
	ab_touches_draw(&m);
}

// SIM set_langue {"v": "langue", "sel": 0}
void abs_set_langue(void)
{
	ab_langue_t m = { 0, 0 };
	ab_langue_draw(&m);
}

// SIM set_discretc {"v": "discretc", "sel": 0}
void abs_set_discretc(void)
{
	ab_discretc_t m = { 0, false };
	ab_discretc_draw(&m);
}
