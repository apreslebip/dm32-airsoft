// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scenes of the team and the identity (Equipe, Fiche, Identité, Position au commandement, La position part par) for
// tools/apreslebip_check.py (see ab_scene_base.c)
#include <string.h>
#include "ab_cmd.h"
#include "ab_equipe.h"
#include "ab_ident.h"

void set(char *d, const char *s);

// The simulator's team (PL), with where ON says they are heard
static void mates(ab_mate_row_t m[4])
{
	static const char *const r[4][6] = {
		{ "MED", "Aigle", "80 m", "O", "A", "12 s" },
		{ "CDG", "Hulky", "120 m", "NE", "AB", "20 s" },
		{ "TIR", "Chris", "310 m", "S", "A", "40 s" },
		{ "OPE", "Louis", "450 m", "N", "A", "4 min" },
	};
	memset(m, 0, sizeof(ab_mate_row_t) * 4);
	for (int i = 0; i < 4; i++) {
		set(m[i].role, r[i][0]);
		set(m[i].name, r[i][1]);
		m[i].has_pos = true;
		set(m[i].dist, r[i][2]);
		set(m[i].dir, r[i][3]);
		set(m[i].cards, r[i][4]);
		set(m[i].age, r[i][5]);
	}
	m[3].old = true;	// 240 s: older than 2 min
	set(m[1].msg, "AU DEPART");	// the simulator's message received from Hulky
}

static void equipe(uint8_t sel)
{
	static ab_equipe_t e;
	memset(&e, 0, sizeof e);
	set(e.sub, "4 membres, par distance");
	e.n = 4;
	e.sel = sel;
	mates(e.m);
	ab_equipe_draw(&e);
}

// SIM equipe0 {"v": "equipe", "sel": 0}
void abs_equipe0(void) { equipe(0); }
// SIM equipe3 {"v": "equipe", "sel": 3}
void abs_equipe3(void) { equipe(3); }

static void fiche(int i)
{
	ab_mate_row_t m[4];
	mates(m);
	ab_fiche_draw(&m[i]);
}

// SIM fiche0 {"v": "fiche", "sel": 0}
void abs_fiche0(void) { fiche(0); }
// SIM fiche1 {"v": "fiche", "sel": 1}
void abs_fiche1(void) { fiche(1); }
// SIM fiche3 {"v": "fiche", "sel": 3}
void abs_fiche3(void) { fiche(3); }

static void identite(uint8_t role, uint8_t sel)
{
	ab_identite_t m;
	memset(&m, 0, sizeof m);
	set(m.id, "ID 2080001");
	set(m.name, "JM");
	m.role = role;
	m.sel = sel;
	ab_identite_draw(&m);
}

// SIM identite {"v": "identite", "sel": 4}
void abs_identite(void) { identite(0, 4); }
// SIM identite_sel {"v": "identite", "role": 4, "sel": 1}
void abs_identite_sel(void) { identite(4, 1); }
// SIM identite_nom {"v": "identite", "sel": -1}
void abs_identite_nom(void) { identite(0, AB_IDENT_NAME); }
// SIM idnom {"v": "nom", "nm": "JEAN-M", "nmFor": "me"}
void abs_idnom(void) { ab_idnom_draw("JEAN-M"); }

static void cmd(uint8_t sel, uint8_t state)
{
	ab_cmd_t m;
	memset(&m, 0, sizeof m);
	m.sel = sel;
	m.state = state;
	set(m.when, "il y a 40 s · ±4 m");
	m.on = state != AB_CMD_OFF;
	m.card = 'A';
	set(m.chan, "GOLF");
	m.rate = AB_RATE_2MIN;
	ab_cmd_draw(&m);
}

// SIM cmd {"v": "cmd", "sel": 0, "cmd": {"on": true, "card": "A", "rate": 1, "last": 40}}
void abs_cmd(void) { cmd(0, AB_CMD_SENT); }
// SIM cmd_nofix {"v": "cmd", "sel": 0, "cmd": {"on": true, "card": "A", "rate": 1, "last": 40}, "gps": {"fix": false, "sats": 2, "acc": 0}}
void abs_cmd_nofix(void) { cmd(0, AB_CMD_NOFIX); }
// SIM cmd_off {"v": "cmd", "sel": 2, "cmd": {"on": false, "card": "A", "rate": 1, "last": 40}}
void abs_cmd_off(void) { cmd(2, AB_CMD_OFF); }

// SIM cmdc {"v": "cmdc", "sel": 0, "cmd": {"on": true, "card": "A", "rate": 1, "last": 40}}
void abs_cmdc(void)
{
	ab_cmdc_t m;
	memset(&m, 0, sizeof m);
	m.sel = 0;
	m.cur = 'A';
	set(m.c[0].list, "TACFOR RDS");
	set(m.c[0].name, "GOLF");
	set(m.c[0].to, " sur GOLF");
	m.c[0].hz = 438250000u;
	m.c[0].dmr = true;
	set(m.c[1].list, "TACFOR RDS");
	set(m.c[1].name, "HAUTE");
	m.c[1].hz = 446006250u;
	ab_cmdc_draw(&m);
}

void scene_home(ab_home_t *m);

// SIM home_cmd {"cmd": {"on": true, "card": "A", "rate": 1, "last": 40}}
void abs_home_cmd(void)
{
	ab_home_t m;
	scene_home(&m);
	m.a.gps = AB_GPS_FIX;
	ab_home_draw(&m);
}
