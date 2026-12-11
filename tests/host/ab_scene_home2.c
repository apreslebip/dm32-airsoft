// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scenes of Home's cards in DMR (the group, a private call, a channel out of the mission), Home with nothing under A,
// and Nouvelle fréq.'s DMR steps, for tools/apreslebip_check.py
#include <string.h>
#include "ab_call.h"
#include "ab_home.h"
#include "ab_nf.h"

void set(char *d, const char *s);
void scene_home(ab_home_t *m);

// SIM home_a {"w": ""}
void abs_home_a(void)
{
	ab_home_t m;
	scene_home(&m);
	m.has_b = false;
	m.add_slot = true;
	ab_home_draw(&m);
}

// SIM home_priv {"priv": 1}
void abs_home_priv(void)
{
	ab_home_t m;
	scene_home(&m);
	set(m.a.big, "HULKY");
	m.a.to_em[0] = 0;
	set(m.a.to, "Privé avec Hulky");
	m.a.amber = true;
	ab_home_draw(&m);
}

// SIM home_hm {"_js": "CH[0].hm=1;CH[0].cc=3;CH[0].it=1;CH[0].n='BRAVO'"}
void abs_home_hm(void)
{
	ab_home_t m;
	scene_home(&m);
	set(m.a.big, "BRAVO");
	m.a.to_em[0] = 0;
	set(m.a.to, "CC 3 · INT 1");
	ab_home_draw(&m);
}

// SIM tx_priv {"v": "emission", "tx": 1, "priv": 1, "txT": "T-4000"}
void abs_tx_priv(void)
{
	ab_call_t c;
	memset(&c, 0, sizeof c);
	c.seconds = 4;
	c.card = 'A';
	set(c.list, "TACFOR RDS");
	set(c.big, "HULKY");
	c.arrow = true;
	c.amber = true;
	set(c.to, "Privé avec Hulky");
	set(c.tag1, "438.250");
	set(c.tag1_sub, "00");
	set(c.tag2, "POWER MID");
	set(c.meter, "Micro");
	set(c.tot, "sur 2:00");
	set(c.key1, "PTT");
	set(c.act1, "Relâcher pour arrêter");
	ab_call_draw(&c);
}

static void nf_dmr(uint8_t step, bool dmr, uint8_t sel)
{
	static ab_nf_t m;
	memset(&m, 0, sizeof m);
	m.step = step;
	m.dmr = dmr;
	m.card = 'A';
	set(m.d, "438250");
	set(m.name, "BRAVO");
	m.cc = 3;
	m.ts = 1;
	m.sel = sel;
	m.nl = 3;
	set(m.list[0], "TACFOR RDS");
	set(m.list[1], "Harmattan");
	set(m.list[2], "Domi");
	m.on[0] = true;
	ab_nf_draw(&m);
}

// SIM nf6 {"v": "nf", "sel": 1, "nf": {"step": 6, "d": "438250", "name": "BRAVO", "ct": "", "ls": [1, 0, 0], "card": "A"}}
void abs_nf6(void) { nf_dmr(6, false, 1); }
// SIM nf7 {"v": "nf", "nf": {"step": 7, "d": "438250", "name": "BRAVO", "ct": "", "ls": [1, 0, 0], "card": "A", "m": "DMR", "cc": 3}}
void abs_nf7(void) { nf_dmr(7, true, 0); }
// SIM nf8 {"v": "nf", "sel": 0, "nf": {"step": 8, "d": "438250", "name": "BRAVO", "ct": "", "ls": [1, 0, 0], "card": "A", "m": "DMR", "cc": 3}}
void abs_nf8(void) { nf_dmr(8, true, 0); }
// SIM nf5d {"v": "nf", "sel": 0, "nf": {"step": 5, "d": "438250", "name": "BRAVO", "ct": "", "ls": [1, 0, 0], "card": "A", "m": "DMR", "cc": 3, "it": 1}}
void abs_nf5d(void) { nf_dmr(5, true, 0); }
