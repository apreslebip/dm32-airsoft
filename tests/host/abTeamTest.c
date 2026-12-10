// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// The team heard on the air (core/ui/ab_team_screen.c) and what uses it: the table from the radio's views (order, the
// oldest out, positions kept), Equipe, Fiche and its Message to the player, Texte's destinations; and the keys the
// Texte and Partage screens took back: PTT sends on Relire (the radio never keys), * erases on Ecrire
#include <stdio.h>
#include <string.h>
#include "sim/ui_sim.h"
#include "ui/ui_app.h"
#include "ui/ab_msg.h"
#include "ui/ab_team.h"
#include "ui/ab_home_radio.h"
#include "ui/ui_nav.h"
#include "config.h"

static int checks, fails;

#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static radio_dmr_call_t call(uint32_t src, const char *name, bool pos, uint32_t dist, uint16_t bearing)
{
	radio_dmr_call_t c;
	memset(&c, 0, sizeof c);
	c.src = src;
	c.dst = 9;
	c.group = true;
	snprintf(c.src_name, sizeof c.src_name, "%s", name);
	c.gps_valid = pos;
	c.gps_range = pos;
	c.gps_dist_m = dist;
	c.gps_bearing = bearing;
	return c;
}

static void test_table(void)
{
	ab_team_mate_t m;
	ab_team_clear();
	CHECK(ab_team_count() == 0 && !ab_team_get(0, &m));
	radio_dmr_call_t a = call(1001, "Paul", true, 120, 45), b = call(1002, "", false, 0, 0),
			 c = call(1003, "Ines", true, 80, 270);
	ab_team_heard(&a, AB_TEAM_CARD_A, 1000);
	ab_team_heard(&b, AB_TEAM_CARD_A, 2000);
	ab_team_heard(&c, AB_TEAM_CARD_B, 3000);
	CHECK(ab_team_count() == 3);
	// by distance, the one without a position last
	CHECK(ab_team_get(0, &m) && m.id == 1003 && m.dist_m == 80 && strcmp(ab_team_dir(&m), "O") == 0);
	CHECK(ab_team_get(1, &m) && m.id == 1001 && strcmp(ab_team_dir(&m), "NE") == 0);
	CHECK(ab_team_get(2, &m) && m.id == 1002 && !m.has_pos);
	char t[24];
	ab_team_name(&m, t, sizeof t);
	CHECK(strcmp(t, "ID 1002") == 0);
	CHECK(!ab_team_get(3, &m));
	// heard again without a position: the last one stays, its age grows; heard on B too
	a = call(1001, "Paul", false, 0, 0);
	ab_team_heard(&a, AB_TEAM_CARD_B, 9000);
	CHECK(ab_team_find(1001, &m) && m.has_pos && m.dist_m == 120 && m.pos_ms == 1000 && m.heard_ms == 9000 &&
	      m.cards == (AB_TEAM_CARD_A | AB_TEAM_CARD_B));
	ab_team_age(m.pos_ms, 9000, t, sizeof t);
	CHECK(strcmp(t, "8 s") == 0);
	ab_team_age(0, 125000, t, sizeof t);
	CHECK(strcmp(t, "2 min") == 0);
	ab_team_dist(&(ab_team_mate_t){ .dist_m = 12500 }, t, sizeof t);
	CHECK(strcmp(t, "12 km") == 0);
	// full: the one heard longest ago goes (1003 at 3000 is older than 1001 at 9000, 1002 at 2000 older still)
	for (uint32_t i = 0; i < AB_TEAM_HEARD - 3u; i++) {
		radio_dmr_call_t x = call(2000 + i, "", false, 0, 0);
		ab_team_heard(&x, AB_TEAM_CARD_A, 10000 + i);
	}
	CHECK(ab_team_count() == AB_TEAM_HEARD);
	radio_dmr_call_t y = call(3000, "Marc", true, 300, 180);
	ab_team_heard(&y, AB_TEAM_CARD_A, 20000);
	CHECK(ab_team_count() == AB_TEAM_HEARD && !ab_team_find(1002, &m) && ab_team_find(1003, &m) &&
	      ab_team_find(3000, &m));
}

static void test_view(void)
{
	static radio_view_t v;
	ab_team_mate_t m;
	ab_team_clear();
	memset(&v, 0, sizeof v);
	v.dmr.own_id = 5000;
	// our own transmission isn't a player
	v.dmr.state = RDMR_TX;
	v.dmr.call = call(5000, "", false, 0, 0);
	ab_team_from_view(&v, AB_TEAM_CARD_A, 100);
	CHECK(ab_team_count() == 0);
	// a call on another talkgroup we don't play isn't one either
	v.dmr.state = RDMR_RX_OTHER;
	v.dmr.call = call(1001, "", true, 10, 0);
	ab_team_from_view(&v, AB_TEAM_CARD_A, 200);
	CHECK(ab_team_count() == 0);
	// a call that plays, its position coming in during the call
	v.dmr.state = RDMR_RX;
	v.dmr.call = call(1001, "Paul", false, 0, 0);
	ab_team_from_view(&v, AB_TEAM_CARD_A, 300);
	CHECK(ab_team_find(1001, &m) && !m.has_pos);
	v.dmr.call = call(1001, "Paul", true, 250, 90);
	ab_team_from_view(&v, AB_TEAM_CARD_A, 400);
	CHECK(ab_team_find(1001, &m) && m.has_pos && m.dist_m == 250 && m.heard_ms == 400);
	// the last call heard, at its own time
	v.dmr.state = RDMR_IDLE;
	v.dmr.last = call(1004, "Sam", true, 40, 0);
	v.dmr.last_ms = 450;
	ab_team_from_view(&v, AB_TEAM_CARD_A, 500);
	CHECK(ab_team_find(1004, &m) && m.heard_ms == 450 && ab_team_get(0, &m) && m.id == 1004);
}

static bool run(const char *script)
{
	char err[300];
	sim_reset(sim_geom_find("240x320i10x5"), SIM_MAP_M);
	if (!sim_run(script, err, sizeof err)) {
		printf("FAIL '%s': %s\n", script, err);
		fails++;
		return false;
	}
	checks++;
	return true;
}

static void test_screens(void)
{
	ab_team_clear();
	radio_dmr_call_t a = call(1001, "Paul", true, 120, 45), c = call(1003, "Ines", true, 80, 270),
			 b = call(1002, "", false, 0, 0);
	ab_team_heard(&a, AB_TEAM_CARD_A, 0);
	ab_team_heard(&c, AB_TEAM_CARD_A, 0);
	ab_team_heard(&b, AB_TEAM_CARD_A, 0);
	// Home's card: the nearest with a position (our screens' text isn't in the simulator's text list: the model)
	if (run("wait:100")) {
		static ab_home_t h;
		ab_home_from_view(sim_view(), &ui_st, &h);
		CHECK(h.has_team && h.team_n == 2 && strcmp(h.team[0].name, "Ines") == 0 &&
		      strcmp(h.team[0].where, "80 m O") == 0 && strcmp(h.team[1].where, "120 m NE") == 0 &&
		      strcmp(h.team_note, "2 plus proches") == 0);
	}
	// Equipe, by distance; PTT talks to the player focused
	run("right 2 expect:screen=ab-equipe expect:focusid=1003");
	run("right 2 down expect:focusid=1001 ptt expect:txid=1001 expect:txpriv=1");
	// the Fiche, then Message: Texte with the player as the destination, sent privately
	run("right 2 down ok expect:screen=ab-fiche expect:focusid=1001 ptt expect:txid=1001 expect:txpriv=1");
	if (run("right 2 down ok ctx expect:screen=ab-texte"))
		CHECK(ab_msg_to.id == 1001 && !ab_msg_to.group && strcmp(ab_msg_to.name, "Paul") == 0);
	// and the message goes to them
	run("right 2 down ok ctx ok pttdown expect:screen=home expect:sent=1 expect:txid=1001 pttup");
}

static void test_keys(void)
{
	// Relire: PTT is kept from the radio and sends; Home gives it back
	run("right 1 ok expect:screen=ab-relire expect:pttblock=1");
	run("right 1 ok pttdown expect:screen=home expect:sent=1 expect:pttblock=0 expect:tx=0 pttup");
	run("right 1 ok back expect:screen=ab-texte expect:pttblock=0 expect:sent=0");
	run("right 1 ok long:back expect:screen=home expect:pttblock=0");
	// Partage's confirm: PTT sends the zone
	run("right 5 ok ok expect:screen=ab-partage3 expect:pttblock=1 pttdown expect:zs_sends=1 expect:pttblock=0 pttup");
	run("right 5 ok ok back expect:screen=ab-partage2 expect:pttblock=0");
	// Ecrire: * erases the last letter
	if (run("right 1 down down down down ok 2 3 quick expect:screen=ab-ecrire"))
		CHECK(strcmp(ab_msg_text, "A") == 0);
}

int main(void)
{
	test_table();
	test_view();
	test_screens();
	test_keys();
	printf("abTeamTest: %d checks, %d failures\n", checks, fails);
	return fails != 0;
}
