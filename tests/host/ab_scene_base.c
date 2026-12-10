// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scenes drawn with the firmware's code for tools/apreslebip_check.py. Each "// SIM name {state}" line names a scene,
// the simulator's state it is compared with (merged into S; "T-<ms>" is that long before the frozen clock), and
// abs_<name>(void) draws it
#include <string.h>
#include "ab_call.h"
#include "ab_ds.h"
#include "ab_home.h"
#include "ab_tiles.h"

void set(char *d, const char *s) { strcpy(d, s); }

void scene_home(ab_home_t *m);
void scene_home(ab_home_t *m)
{
	memset(m, 0, sizeof *m);
	m->a.kind = AB_CARD_A;
	m->a.expanded = true;
	set(m->a.list, "TACFOR RDS");
	set(m->a.state, "PTT");
	set(m->a.big, "GOLF");
	set(m->a.to_em, "Groupe");
	set(m->a.to, " · 8 radios");
	set(m->a.freq, "438.250");
	set(m->a.freq_sub, "00");
	set(m->a.tag2, "POWER MID");
	m->has_b = true;
	m->b.kind = AB_CARD_B;
	set(m->b.list, "TACFOR RDS");
	set(m->b.state, "écoute");
	set(m->b.line, "HAUTE · 446.006");
	set(m->b.freq_sub, "25");
	m->has_team = true;
	set(m->team_note, "3 plus proches");
	m->team_n = 3;
	set(m->team[0].name, "Aigle");
	set(m->team[0].where, "80 m O");
	set(m->team[1].name, "Hulky");
	set(m->team[1].where, "120 m NE");
	set(m->team[2].name, "Chris");
	set(m->team[2].where, "310 m S");
	set(m->bar_left_key, "P1");
	set(m->bar_left, "Réglages");
	m->bar_left_card = 'A';
	set(m->bar_right_key, "P2");
	set(m->bar_right, "Menu");
}

static void scene_tx(ab_call_t *c)
{
	memset(c, 0, sizeof *c);
	c->seconds = 5;
	c->card = 'A';
	set(c->list, "TACFOR RDS");
	set(c->big, "GOLF");
	c->arrow = true;
	set(c->to_em, "Groupe");
	set(c->to, " · 8 radios");
	set(c->tag1, "438.250");
	set(c->tag1_sub, "00");
	set(c->tag2, "POWER MID");
	set(c->meter, "Micro");
	set(c->tot, "sur 2:00");
	set(c->key1, "PTT");
	set(c->act1, "Relâcher pour arrêter");
}

static void scene_rx(ab_call_t *c)
{
	memset(c, 0, sizeof *c);
	c->rx = true;
	c->seconds = 3;
	c->card = 'A';
	set(c->list, "TACFOR RDS");
	set(c->big, "PAUL");
	c->arrow = true;
	set(c->tag_role, "CHEF");
	set(c->tag1, "120 m NE");
	c->tags_first = true;
	set(c->to_em, "parle à");
	set(c->to, " Golf");
	set(c->meter, "Signal");
	c->lit = 7;
	set(c->key1, "PTT");
	set(c->act1, "Répondre");
	set(c->key2, "SK1");
	set(c->act2, "Paul seul");
}

// rx with a name longer than the line: cut with an ellipsis
static void scene_rx_long(ab_call_t *c)
{
	scene_rx(c);
	set(c->big, "Q1ABC JOE");
	set(c->act2, "Q1ABC Joe seul");
}

static void tile(ab_tiles_t *m, const char *l, const char *v, const char *sub)
{
	ab_tile_t *t = &m->t[m->n++];
	set(t->label, l);
	set(t->value, v);
	set(t->vsub, sub);
}

// P1 on Home: A's settings, the power tile selected
static void scene_tiles(ab_tiles_t *m)
{
	memset(m, 0, sizeof *m);
	m->card = 'A';
	set(m->head, "TACFOR RDS · DMR");
	set(m->name, "GOLF");
	set(m->freq, "438.250");
	set(m->freq_sub, "00");
	tile(m, "Canal", "CH 01", "");
	tile(m, "Puiss.", "Moyenne", "");
	tile(m, "A qui", "Golf", "");
	tile(m, "Interv.", "2", "");
	tile(m, "Couleur", "CC 1", "");
	tile(m, "Nom", "GOLF", "");
	tile(m, "Fréq.", "438.250", "00");
	tile(m, "Mode", "DMR", "");
	tile(m, "Son PTT", "Oui", "");
	m->sel = 1;
	set(m->hint, "Puissance d'emission");
}


// SIM home {}
void abs_home(void)
{
	ab_home_t m;
	scene_home(&m);
	ab_home_draw(&m);
}

// SIM tx {"v": "emission", "tx": 1, "txT": "T-5000"}
void abs_tx(void)
{
	ab_call_t c;
	scene_tx(&c);
	ab_call_draw(&c);
}

// SIM rx {"rx": {"on": "A", "who": "Paul", "to": "Golf", "role": "CHEF", "dist": "120 m NE", "t": "T-3000"}}
void abs_rx(void)
{
	ab_call_t c;
	scene_rx(&c);
	ab_call_draw(&c);
}

// SIM rx_long {"rx": {"on": "A", "who": "Q1ABC Joe", "to": "Golf", "role": "CHEF", "dist": "120 m NE", "t": "T-3000"}}
void abs_rx_long(void)
{
	ab_call_t c;
	scene_rx_long(&c);
	ab_call_draw(&c);
}

// SIM tiles {"v": "tiles", "sel": 1}
void abs_tiles(void)
{
	static ab_tiles_t m;
	scene_tiles(&m);
	ab_tiles_draw(&m);
}

// SIM apps {"v": "apps", "sel": 2}
void abs_apps(void)
{
	ab_apps_draw(2);
}

// SIM home_msg {"unA": 2, "lastA": "EN POSITION"}
void abs_home_msg(void)
{
	ab_home_t m;
	scene_home(&m);
	set(m.a.msg, "EN POSITION");
	m.a.msg_more = 1;
	set(m.bar_left, "Lire");
	m.bar_left_card = 0;
	set(m.bar_right_key, "⌂");
	set(m.bar_right, "Marquer lu");
	ab_home_draw(&m);
}

// SIM home_scan {"w": "S", "hit": false}
void abs_home_scan(void)
{
	ab_home_t m;
	scene_home(&m);
	memset(&m.b, 0, sizeof m.b);
	m.b.kind = AB_CARD_SCAN;
	set(m.b.list, "Scan · Harmattan");
	set(m.b.line, "446.118");
	set(m.b.freq_sub, "75");
	m.b.sweep = true;
	m.b.sweep_pos = 40;
	ab_home_draw(&m);
}
