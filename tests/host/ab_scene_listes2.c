// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scenes of the list screens around the card (ab_pickers.h) for tools/apreslebip_check.py (see ab_scene_base.c)
#include <string.h>
#include "ab_pickers.h"
#include "ab_tiles.h"

void set(char *d, const char *s);

static void row(ab_pk_rows_t *m, const char *tag, const char *name, const char *right, const char *right_sub,
		const char *sub)
{
	ab_pk_row_t *r = &m->r[m->n++];
	set(r->tag, tag);
	set(r->name, name);
	set(r->right, right);
	set(r->right_sub, right_sub);
	set(r->sub, sub);
	m->total = m->n;
}

// SIM notes_empty {"v": "notes", "sel": 0, "notes": []}
void abs_notes_empty(void)
{
	static ab_pk_rows_t m;
	memset(&m, 0, sizeof m);
	ab_notes_draw(&m);
}

// SIM notes_one {"v": "notes", "sel": 0}
void abs_notes_one(void)
{
	static ab_pk_rows_t m;
	memset(&m, 0, sizeof m);
	row(&m, "", "446.143", "3 min", "", "pas de CTCSS");
	set(m.r[0].name_sub, "75");
	ab_notes_draw(&m);
}

// SIM picker_a {"v": "picker", "sel": 1}
void abs_picker_a(void)
{
	static ab_pk_rows_t m;
	memset(&m, 0, sizeof m);
	row(&m, "DMR", "GOLF", "438.250", "00", "");
	row(&m, "FM", "HAUTE", "446.006", "25", "");
	m.sel = 1;
	ab_picker_draw(&m, "TACFOR RDS", 'A');
}

// SIM picker_b {"v": "bpick", "sel": 1}
void abs_picker_b(void)
{
	static ab_pk_rows_t m;
	memset(&m, 0, sizeof m);
	row(&m, "", "GOLF", "438.250", "00", "");
	row(&m, "", "HAUTE", "446.006", "25", "");
	m.sel = 1;
	ab_picker_draw(&m, "TACFOR RDS", 'B');
}

// SIM sousa_canal {"v": "sousA", "sel": 0}
void abs_sousa_canal(void)
{
	ab_sousa_draw(0);
}

// SIM sousa_rien {"v": "sousA", "sel": 2}
void abs_sousa_rien(void)
{
	ab_sousa_draw(2);
}

// SIM scanlist_domi {"v": "scanlist", "sel": 2}
void abs_scanlist_domi(void)
{
	static ab_pk_rows_t m;
	memset(&m, 0, sizeof m);
	row(&m, "", "Toute la bande", "VHF+UHF", "", "");
	row(&m, "", "Toutes", "11 canaux", "", "");
	row(&m, "", "TACFOR RDS", "2 canaux", "", "");
	row(&m, "", "Harmattan", "6 canaux", "", "");
	row(&m, "", "Domi", "3 canaux", "", "");
	m.sel = 2;
	ab_scanlist_draw(&m);
}

// SIM nom_golf {"v": "nom", "nm": "GOLF"}
void abs_nom_golf(void)
{
	ab_nom_draw("TACFOR RDS", "GOLF");
}

// SIM aqui_golf {"v": "aqui", "sel": 0}
void abs_aqui_golf(void)
{
	static ab_pk_rows_t m;
	memset(&m, 0, sizeof m);
	row(&m, "GRP", "Golf", "actuel", "", "TG 1");
	m.r[0].cur = true;
	row(&m, "GRP", "Chefs", "", "", "TG 2");
	row(&m, "GRP", "Tous", "", "", "TG 3");
	row(&m, "SEUL", "Aigle", "80 m O", "", "Médic");
	row(&m, "SEUL", "Hulky", "120 m NE", "", "Chef");
	ab_aqui_draw(&m, "Golf", true);
}

// SIM tiles_fedit {"v": "tiles", "sel": 6, "fedit": true, "fe": "446"}
void abs_tiles_fedit(void)
{
	static ab_tiles_t m;
	static const char *const t[9][2] = { { "Canal", "CH 01" }, { "Puiss.", "Moyenne" }, { "A qui", "Golf" },
					     { "Interv.", "2" }, { "Couleur", "CC 1" }, { "Nom", "GOLF" },
					     { "Fréq.", "446" }, { "Mode", "DMR" }, { "Son PTT", "Oui" } };
	memset(&m, 0, sizeof m);
	m.card = 'A';
	set(m.head, "TACFOR RDS · DMR");
	set(m.name, "GOLF");
	set(m.freq, "438.250");
	set(m.freq_sub, "00");
	for (int i = 0; i < 9; i++) {
		set(m.t[i].label, t[i][0]);
		set(m.t[i].value, t[i][1]);
	}
	m.n = 9;
	m.sel = 6;
	m.t[6].edit = m.edit = true;
	set(m.hint, "6 chiffres, en MHz");
	ab_tiles_draw(&m);
}
