// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scenes of Notes with notes in it (ab_pickers.h ab_notes_draw) for tools/apreslebip_check.py (see ab_scene_base.c)
#include <string.h>
#include "ab_pickers.h"

void set(char *d, const char *s);

static void note(ab_pk_rows_t *m, const char *f, const char *small, const char *age, const char *ct)
{
	ab_pk_row_t *r = &m->r[m->n++];
	set(r->name, f);
	set(r->name_sub, small);
	set(r->right, age);
	set(r->sub, ct);
	m->total = m->n;
}

static void three(uint8_t sel)
{
	static ab_pk_rows_t m;
	memset(&m, 0, sizeof m);
	note(&m, "446.093", "75", "0 min", "CT 88.5");
	note(&m, "446.143", "75", "3 min", "pas de CTCSS");
	note(&m, "446.118", "75", "12 min", "CT 67.0");
	m.sel = sel;
	ab_notes_draw(&m);
}

// SIM notes_three {"v": "notes", "sel": 0, "notes": [{"f": "446.093", "ct": "88.5", "t": "0 min"}, {"f": "446.143", "ct": "", "t": "3 min"}, {"f": "446.118", "ct": "67.0", "t": "12 min"}]}
void abs_notes_three(void)
{
	three(0);
}

// SIM notes_three_sel2 {"v": "notes", "sel": 2, "notes": [{"f": "446.093", "ct": "88.5", "t": "0 min"}, {"f": "446.143", "ct": "", "t": "3 min"}, {"f": "446.118", "ct": "67.0", "t": "12 min"}]}
void abs_notes_three_sel2(void)
{
	three(2);
}
