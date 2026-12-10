// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scenes of the field screens (Scope, Copy, Partage, Envoi, Radio FM, Nouvelle fréq.) for
// tools/apreslebip_check.py (see ab_scene_base.c)
#include <string.h>
#include "ab_copy.h"
#include "ab_fm.h"
#include "ab_nf.h"
#include "ab_partage.h"
#include "ab_scope.h"

void set(char *d, const char *s);

// SIM scope10 {"v": "scope", "mk": 10}
void abs_scope10(void)
{
	static const uint8_t b[24] = { 3, 4, 5, 4, 6, 5, 14, 8, 5, 4, 18, 6, 5, 4, 4, 5, 6, 4, 3, 4, 3, 2, 3, 2 };
	static ab_scope_t m;
	memset(&m, 0, sizeof m);
	set(m.band, "UHF");
	m.center_hz = 446100000u;
	for (int k = 0; k < 24; k++)
		m.bars[k] = (uint8_t)(b[k] * 4);
	m.mk = 10;
	set(m.left, "PMR 1");
	set(m.right, "PMR 16");
	set(m.cursor, "Curseur · PMR 7");
	m.cursor_hz = 446081250u;
	m.smeter = 16;
	ab_scope_draw(&m);
}

static void copy(uint8_t step, int pm)
{
	ab_copy_t m = { .step = step, .permille = pm, .hz = 446093750u };
	set(m.ctcss, "88.5");
	ab_copy_draw(&m);
}

// SIM copy1 {"v": "copy", "cpT": "T-1500"}
void abs_copy1(void) { copy(1, 500); }
// SIM copy2 {"v": "copy", "cpT": "T-4500"}
void abs_copy2(void) { copy(2, 500); }
// SIM copy3 {"v": "copy", "cpT": "T-7000"}
void abs_copy3(void) { copy(3, 0); }

// SIM partage1 {"v": "partage", "sel": 1}
void abs_partage1(void)
{
	static ab_partage_t m;
	static const char *const r[4][2] = { { "TACFOR RDS", "2 canaux" }, { "Harmattan", "6 canaux" },
					     { "Domi", "3 canaux" }, { "Messages rapides", "4" } };
	memset(&m, 0, sizeof m);
	m.n = 4;
	m.sel = 1;
	for (int i = 0; i < 4; i++) {
		set(m.name[i], r[i][0]);
		set(m.count[i], r[i][1]);
	}
	ab_partage_draw(&m);
}

// SIM partage2 {"v": "partage2", "sel": 0, "pQuoi": "Harmattan"}
void abs_partage2(void)
{
	static const ab_partage_ch_t a = { "TACFOR RDS", "GOLF", 438250000u, "DMR" };
	static const ab_partage_ch_t b = { "TACFOR RDS", "HAUTE", 446006250u, "FM" };
	ab_partage2_draw("Harmattan", &a, &b, 0);
}
// SIM partage2_both {"v": "partage2", "sel": 2, "pQuoi": "Harmattan"}
void abs_partage2_both(void)
{
	static const ab_partage_ch_t a = { "TACFOR RDS", "GOLF", 438250000u, "DMR" };
	static const ab_partage_ch_t b = { "TACFOR RDS", "HAUTE", 446006250u, "FM" };
	ab_partage2_draw("Harmattan", &a, &b, 2);
}
// SIM partage3 {"v": "partage3", "pQuoi": "Harmattan", "pQui": "canal A"}
void abs_partage3(void) { ab_partage3_draw("Harmattan", "canal A", "PTT"); }
// SIM partage_envoi {"v": "envoi", "pQuoi": "Harmattan", "pQui": "canal A", "enS": "T-750"}
void abs_partage_envoi(void) { ab_envoi_draw("Harmattan", "canal A", 500, "2 / 3"); }

// SIM fm3 {"v": "fm", "fm": 3}
void abs_fm3(void)
{
	ab_fm_t m;
	memset(&m, 0, sizeof m);
	set(m.sub_l, "ROCK · stéréo");
	set(m.sub_r, "4 / 8");
	set(m.freq, "98.5");
	set(m.prev, "94.1");
	set(m.next, "101.1");
	ab_fm_draw(&m);
}

static void nf(uint8_t step, const char *d, const char *name, const char *ct, uint8_t sel)
{
	static ab_nf_t m;
	memset(&m, 0, sizeof m);
	m.step = step;
	m.card = 'A';
	set(m.d, d);
	set(m.name, name);
	set(m.ct, ct);
	m.sel = sel;
	m.nl = 3;
	set(m.list[0], "TACFOR RDS");
	set(m.list[1], "Harmattan");
	set(m.list[2], "Domi");
	m.on[0] = true;
	ab_nf_draw(&m);
}

// SIM nf1 {"v": "nf", "nf": {"step": 1, "d": "44609", "name": "", "ct": "", "ls": [1, 0, 0], "card": "A"}}
void abs_nf1(void) { nf(1, "44609", "", "", 0); }
// SIM nf1b {"v": "nf", "nf": {"step": 1, "d": "4", "name": "", "ct": "", "ls": [1, 0, 0], "card": "A"}}
void abs_nf1b(void) { nf(1, "4", "", "", 0); }
// SIM nf2 {"v": "nf", "sel": 0, "nf": {"step": 2, "d": "446093", "name": "", "ct": "", "ls": [1, 0, 0], "card": "A"}}
void abs_nf2(void) { nf(2, "446093", "", "", 0); }
// SIM nf3 {"v": "nf", "nf": {"step": 3, "d": "446093", "name": "SIERRA", "ct": "", "ls": [1, 0, 0], "card": "A"}}
void abs_nf3(void) { nf(3, "446093", "SIERRA", "", 0); }
// SIM nf4 {"v": "nf", "nf": {"step": 4, "d": "446093", "name": "SIERRA", "ct": "88.5", "ls": [1, 0, 0], "card": "A"}}
void abs_nf4(void) { nf(4, "446093", "SIERRA", "88.5", 0); }
// SIM nf5 {"v": "nf", "sel": 0, "nf": {"step": 5, "d": "446093", "name": "SIERRA", "ct": "88.5", "ls": [1, 0, 0], "card": "A"}}
void abs_nf5(void) { nf(5, "446093", "SIERRA", "88.5", 0); }
// SIM nf5s {"v": "nf", "sel": 3, "nf": {"step": 5, "d": "446093", "name": "SIERRA", "ct": "88.5", "ls": [1, 0, 0], "card": "A"}}
void abs_nf5s(void) { nf(5, "446093", "SIERRA", "88.5", 3); }
