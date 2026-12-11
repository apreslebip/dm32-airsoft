// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scenes of the Texte app (texte, relire, ecrire, msgs) and of the discreet screen for tools/apreslebip_check.py
// (see ab_scene_base.c)
#include <string.h>
#include "ab_msg.h"

void set(char *d, const char *s);

static void texte_card(uint8_t sel, char card, const char *name)
{
	static ab_texte_t m;
	static const char *const q[AB_QUICK_N] = { "EN POSITION", "AU DEPART", "RAS", "RECU" };
	memset(&m, 0, sizeof m);
	m.d.card = card;
	set(m.d.name, name);
	m.sel = sel;
	for (int i = 0; i < AB_QUICK_N; i++)
		set(m.quick[i], q[i]);
	ab_texte_draw(&m);
}

static void texte(uint8_t sel) { texte_card(sel, 'A', "Golf"); }

// SIM texte_ab {"v": "texte", "sel": 1, "tCard": "AB", "tDest": "Golf", "w": "B", "wList": 0, "wCh": 1}
void abs_texte_ab(void) { texte_card(1, 'X', "Golf + HAUTE"); }
// SIM texte_b {"v": "texte", "sel": 2, "tCard": "B", "tDest": "Golf", "w": "B", "wList": 0, "wCh": 1}
void abs_texte_b(void) { texte_card(2, 'B', "HAUTE"); }

// SIM texte_quick {"v": "texte", "sel": 0, "tCard": "A", "tDest": "Golf"}
void abs_texte_quick(void) { texte(0); }

// SIM texte_write {"v": "texte", "sel": 4, "tCard": "A", "tDest": "Golf"}
void abs_texte_write(void) { texte(4); }

// SIM relire_short {"v": "relire", "tCard": "A", "tDest": "Golf", "tMsg": "EN POSITION"}
void abs_relire_short(void)
{
	static ab_relire_t m;
	memset(&m, 0, sizeof m);
	m.d.card = 'A';
	set(m.d.name, "Golf");
	set(m.d.count, "11 / 140");
	set(m.text, "EN POSITION");
	set(m.send_key, "PTT");
	ab_relire_draw(&m);
}

// SIM relire_long {"v": "relire", "tCard": "A", "tDest": "Golf", "tMsg": "CONTACT 2 VEH NORD FERME DANS LA CLAIRIERE AU SUD"}
void abs_relire_long(void)
{
	static ab_relire_t m;
	memset(&m, 0, sizeof m);
	m.d.card = 'A';
	set(m.d.name, "Golf");
	set(m.d.count, "49 / 140");
	set(m.text, "CONTACT 2 VEH NORD FERME DANS LA CLAIRIERE AU SUD");
	set(m.send_key, "PTT");
	ab_relire_draw(&m);
}

// SIM ecrire_ab {"v": "ecrire", "tCard": "AB", "tDest": "Golf", "w": "B", "wList": 0, "wCh": 1, "wr": "RAS"}
void abs_ecrire_ab(void)
{
	static ab_ecrire_t m;
	memset(&m, 0, sizeof m);
	m.d.card = 'X';
	set(m.d.name, "Golf + HAUTE");
	set(m.d.count, "3 / 140");
	set(m.text, "RAS");
	set(m.del_key, "*");
	ab_ecrire_draw(&m);
}

// SIM ecrire_text {"v": "ecrire", "tCard": "A", "tDest": "Paul", "wr": "CONTACT 2 VEH NORD FERME"}
void abs_ecrire_text(void)
{
	static ab_ecrire_t m;
	memset(&m, 0, sizeof m);
	m.d.card = 'A';
	set(m.d.name, "Paul");
	set(m.d.count, "24 / 140");
	set(m.text, "CONTACT 2 VEH NORD FERME");
	set(m.del_key, "*");
	ab_ecrire_draw(&m);
}

static void row(ab_msg_row_t *r, bool in, const char *name, const char *age, const char *text)
{
	r->in = in;
	set(r->name, name);
	set(r->age, age);
	set(r->text, text);
}

// SIM msgs_two {"v": "msgs", "sel": 0}
void abs_msgs_two(void)
{
	static ab_msgs_t m;
	memset(&m, 0, sizeof m);
	m.n = 3;
	row(&m.row[0], true, "Hulky", "2 min", "AU DEPART");
	row(&m.row[1], false, "Golf", "5 min", "EN POSITION");
	row(&m.row[2], false, "Hulky", "Remis", "RAS");
	set(m.del_key, "*");
	ab_msgs_draw(&m);
}

// SIM msgs_four {"v": "msgs", "sel": 1, "msgs": [{"d": "Reçu · Paul", "t": "AU DEPART", "a": "2 min", "r": 1}, {"d": "Envoyé · Golf", "t": "EN POSITION", "a": "5 min"}, {"d": "Reçu · Ines", "t": "CONTACT 2 VEH NORD FERME", "a": "9 min", "r": 1}, {"d": "Envoyé · Chefs", "t": "RAS", "a": "12 min"}]}
void abs_msgs_four(void)
{
	static ab_msgs_t m;
	memset(&m, 0, sizeof m);
	m.n = 4;
	m.sel = 1;
	row(&m.row[0], true, "Paul", "2 min", "AU DEPART");
	row(&m.row[1], false, "Golf", "5 min", "EN POSITION");
	row(&m.row[2], true, "Ines", "9 min", "CONTACT 2 VEH NORD FERME");
	row(&m.row[3], false, "Chefs", "12 min", "RAS");
	set(m.del_key, "*");
	ab_msgs_draw(&m);
}

// SIM msgs_none {"v": "msgs", "sel": 0, "msgs": []}
void abs_msgs_none(void)
{
	static ab_msgs_t m;
	memset(&m, 0, sizeof m);
	set(m.del_key, "*");
	ab_msgs_draw(&m);
}

// SIM discret_ab {"v": "discret"}
void abs_discret_ab(void)
{
	static ab_discret_t m;
	memset(&m, 0, sizeof m);
	set(m.ptt.pre, "PTT sur ");
	m.ptt.card = 'A';
	set(m.ptt.post, " GOLF");
	set(m.watch.pre, "Ecoute aussi ");
	m.watch.card = 'B';
	set(m.watch.post, " HAUTE");
	ab_discret_draw(&m);
}

// SIM discret_a {"v": "discret", "w": "A"}
void abs_discret_a(void)
{
	static ab_discret_t m;
	memset(&m, 0, sizeof m);
	set(m.ptt.pre, "PTT sur ");
	m.ptt.card = 'A';
	set(m.ptt.post, " GOLF");
	m.watch.card = 'A';
	set(m.watch.post, " seul");
	ab_discret_draw(&m);
}

// SIM msgs_cards {"v": "msgs", "sel": 1, "msgs": [{"d": "Reçu · A · Ines", "t": "EN POSITION", "a": "0 min", "r": 1}, {"d": "Reçu · B · HAUTE", "t": "AU DEPART", "a": "1 min", "r": 1}, {"d": "Envoyé · Golf", "t": "RAS", "a": "5 min"}]}
void abs_msgs_cards(void)
{
	static ab_msgs_t m;
	memset(&m, 0, sizeof m);
	m.n = 3;
	m.sel = 1;
	static const struct { bool in; char card; const char *name, *age, *text; } r[3] = {
		{ true, 'A', "Ines", "0 min", "EN POSITION" }, { true, 'B', "HAUTE", "1 min", "AU DEPART" },
		{ false, 0, "Golf", "5 min", "RAS" } };
	for (int i = 0; i < 3; i++) {
		m.row[i].in = r[i].in;
		m.row[i].card = r[i].card;
		set(m.row[i].name, r[i].name);
		set(m.row[i].age, r[i].age);
		set(m.row[i].text, r[i].text);
	}
	set(m.del_key, "*");
	ab_msgs_draw(&m);
}
