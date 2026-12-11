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
#include "ui/ab_aqui.h"
#include "ui/ab_cot.h"
#include "ui/ab_ident.h"
#include "ui/ab_team.h"
#include "ui/ab_home_radio.h"
#include "ui/ui_nav.h"
#include "config.h"

static int checks, fails;

// The data service's last text message event, as the tests set it (ab_msg.h: the firmware reads dmr_data_api.h)
static uint32_t sms_serial;
static uint8_t sms_kind;
uint8_t ab_sms_result(uint32_t *serial)
{
	*serial = sms_serial;
	return sms_kind;
}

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

// The knob: the DM-32's key map in the simulator has none, so its step goes to the UI as the radio's input would
static void enc(int n)
{
	for (int i = 0; i < (n < 0 ? -n : n); i++) {
		input_event_t ev = { ACT_ENC_STEP, GESTURE_DOWN, (int8_t)(n > 0 ? 1 : -1) };
		ui_app_key(&ev);
	}
}

// More keys on the screens as they are
static bool more(const char *script)
{
	char err[300];
	if (!sim_run(script, err, sizeof err)) {
		printf("FAIL '%s': %s\n", script, err);
		fails++;
		return false;
	}
	checks++;
	return true;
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

// A position 2 min old is old: still there, by distance, said old (the lists dim it)
static void test_old(void)
{
	ab_team_mate_t m;
	ab_team_clear();
	radio_dmr_call_t a = call(1001, "Paul", true, 120, 45), c = call(1003, "Ines", true, 80, 270);
	ab_team_heard(&a, AB_TEAM_CARD_A, 1000);
	ab_team_heard(&c, AB_TEAM_CARD_A, 100000);
	ab_team_now(1000u + AB_TEAM_POS_OLD_MS - 1u);
	CHECK(ab_team_find(1001, &m) && m.has_pos && !m.old);
	ab_team_now(1000u + AB_TEAM_POS_OLD_MS);
	CHECK(ab_team_find(1001, &m) && m.has_pos && m.old && m.dist_m == 120);
	CHECK(ab_team_get(0, &m) && m.id == 1003 && !m.old && ab_team_get(1, &m) && m.id == 1001 && m.old);
	// a new position lights it again
	a.gps_dist_m = 60;
	ab_team_heard(&a, AB_TEAM_CARD_A, 200000);
	CHECK(ab_team_find(1001, &m) && !m.old && m.dist_m == 60);
	char t[16];
	ab_team_age(0, 240000, t, sizeof t);
	CHECK(strcmp(t, "4 min") == 0);
	ab_team_age(0, 89000, t, sizeof t);
	CHECK(strcmp(t, "1 min") == 0);
	ab_team_age(0, 90000, t, sizeof t);
	CHECK(strcmp(t, "2 min") == 0);	// rounded, as the simulator's AGE
}

// Roles come with the other radios' positions to the command post (ab_cot.h), through the data service's hook
static void test_roles(void)
{
	static radio_view_t v;
	ab_team_mate_t m;
	char ev[400];
	ab_team_clear();
	radio_dmr_call_t a = call(1001, "Paul", true, 120, 45);
	ab_team_heard(&a, AB_TEAM_CARD_A, 1000);
	CHECK(ab_team_find(1001, &m) && m.role == -1);
	ab_cot_t c = { 1001u, "Paul", "Medic", 488566000, -23522000, 4, 311226u, 235500u };
	size_t n = ab_cot_build(ev, sizeof ev, &c);
	CHECK(n > 0);
	ab_team_role_rx(1001, (const uint8_t *)ev, (int)n);
	CHECK(ab_team_find(1001, &m) && m.role == -1);	// taken in at the UI's next view
	memset(&v, 0, sizeof v);
	ab_team_from_view(&v, AB_TEAM_CARD_A, 2000);
	CHECK(ab_team_find(1001, &m) && m.role == ab_role_find("MED"));
	// a radio not heard on voice yet keeps its role for when it is
	c.id = 1002;
	c.role = "Team Lead";
	n = ab_cot_build(ev, sizeof ev, &c);
	ab_team_role_rx(1002, (const uint8_t *)ev, (int)n);
	ab_team_from_view(&v, AB_TEAM_CARD_A, 3000);
	CHECK(!ab_team_find(1002, &m) && ab_team_role(1002) == ab_role_find("CDG"));
	// not an event, an unknown role: nothing
	ab_team_role_rx(1003, (const uint8_t *)"hello", 5);
	c.id = 1003;
	c.role = "Cook";
	n = ab_cot_build(ev, sizeof ev, &c);
	ab_team_role_rx(1003, (const uint8_t *)ev, (int)n);
	ab_team_from_view(&v, AB_TEAM_CARD_A, 4000);
	CHECK(ab_team_role(1003) == -1);
	// a role changed
	c.id = 1001;
	c.role = "Sniper";
	n = ab_cot_build(ev, sizeof ev, &c);
	ab_team_role_rx(1001, (const uint8_t *)ev, (int)n);
	ab_team_from_view(&v, AB_TEAM_CARD_A, 5000);
	CHECK(ab_team_role(1001) == ab_role_find("TIR"));
}

// A qui: the groups, the last caller, the players with a position by distance; PTT talks to the row right away,
// not to the target in force, and Home follows; OK keeps it
static void test_aqui(void)
{
	ab_team_clear();
	radio_dmr_call_t a = call(1001, "Paul", true, 120, 45), c = call(1003, "Ines", true, 80, 270),
			 b = call(1002, "Sam", false, 0, 0);
	ab_team_heard(&a, AB_TEAM_CARD_A, 0);
	ab_team_heard(&c, AB_TEAM_CARD_A, 0);
	ab_team_heard(&b, AB_TEAM_CARD_A, 0);
	// USA (the channel's own), World, N.Amer, Mass, TAC 310 (its RX list), the last caller, Ines, Paul; Sam (no
	// position) isn't there
	run("rx:1234,3100,g rxend left 3 ok expect:screen=ab-aqui expect:focusid=3100 down expect:focusid=91 "
	    "down down down down expect:focusid=1234 down expect:focusid=1003 down expect:focusid=1001 "
	    "down expect:focusid=3100");
	run("left 3 ok down down down down down down expect:focusid=1001 ptt expect:txid=1001 expect:txpriv=1 "
	    "expect:screen=home");
	run("left 3 ok down expect:focusid=91 ok expect:screen=home expect:talk=91");
	// Home's knob steps through the same list
	ab_team_clear();
	ab_team_heard(&c, AB_TEAM_CARD_A, 0);
	if (run("wait:100")) {
		CHECK(ab_aqui_step(-1) && sim_view()->dmr.target_id == 1003);
		CHECK(ab_aqui_step(1) && sim_view()->dmr.target_id == 3100);
	}
}

// Texte: the knob goes through A's target, then A's RX list's talkgroups and the players with a position; 140
// characters in DMR; a message to one player shows "Remis" once its delivery comes back
static void test_texte(void)
{
	ab_team_clear();
	radio_dmr_call_t c = call(1003, "Ines", true, 80, 270), b = call(1002, "Sam", false, 0, 0);
	ab_team_heard(&c, AB_TEAM_CARD_A, 0);
	ab_team_heard(&b, AB_TEAM_CARD_A, 0);
	if (run("right 1 expect:screen=ab-texte"))
		CHECK(ab_msg_to.card == 'A' && ab_msg_to.id == 3100 && ab_msg_to.group && ab_msg_max() == AB_MSG_LEN);
	if (run("right 1")) {
		enc(1);
		CHECK(ab_msg_to.id == 91 && ab_msg_to.group);
		enc(4);
		CHECK(ab_msg_to.id == 1003 && !ab_msg_to.group && strcmp(ab_msg_to.name, "Ines") == 0);
		enc(1);
		CHECK(ab_msg_to.id == 3100);	// Sam has no position: not there
	}
	// 140 characters typed at most
	char keys[1200] = "right 1 down down down down ok";
	for (int i = 0; i < 145; i++)
		strcat(keys, i % 2 ? " 2" : " 3");
	if (run(keys))
		CHECK(strlen(ab_msg_text) == AB_MSG_LEN);
	// sent to Ines: delivered
	sms_serial = 10;
	sms_kind = AB_SMS_NONE;
	if (run("right 1") && (enc(-1), more("ok pttdown expect:sent=1 expect:txid=1003 pttup wait:200"))) {
		CHECK(ab_msg_sent_count() > 0 && ab_msg_sent(0)->to_one && !ab_msg_sent(0)->delivered);
		sms_serial = 11;
		sms_kind = AB_SMS_DELIVERED;
		run("wait:200");
		CHECK(ab_msg_sent(0)->delivered);
	}
	// to a talkgroup: nothing to watch
	sms_serial = 20;
	sms_kind = AB_SMS_NONE;
	if (run("right 1 ok pttdown expect:sent=1 pttup")) {
		sms_serial = 21;
		sms_kind = AB_SMS_DELIVERED;
		run("wait:200");
		CHECK(!ab_msg_sent(0)->to_one && !ab_msg_sent(0)->delivered);
	}
	// on FM: refused before anything is written, as the simulator
	run("dlmode:fm right 1 ok expect:toast=Pas_de_texte_en_FM expect:screen=ab-texte");
	// B under A (a DMR channel): the knob goes A, B, A et B; A et B sends on A (PTT's), then PTT goes to B for its
	// send, and comes back
	sms_serial = 30;
	sms_kind = AB_SMS_NONE;
	if (run("ok down ok down ok expect:dual=1 expect:sel=A right 1")) {
		enc(1);
		CHECK(ab_msg_to.card == 'B' && ab_msg_to.id != 0);
		enc(1);
		CHECK(ab_msg_to.card == 'X' && ab_msg_to.id == 3100 && ab_msg_to.id_b != 0);
		if (more("ok pttdown expect:sent=1 expect:txid=3100 pttup expect:screen=home wait:200 expect:sel=A")) {
			sms_serial = 31;
			sms_kind = AB_SMS_SENT;
			more("wait:500 expect:sel=B expect:sent=2");
			sms_serial = 32;
			more("wait:500 expect:sel=A expect:sent=2");
			CHECK(ab_msg_sent(0)->card == 0 && strcmp(ab_msg_sent(0)->name, "A et B") == 0 && !ab_msg_sent(0)->to_one);
		}
	}
	ab_msg_sent_clear();
	sms_kind = AB_SMS_NONE;
}

int main(void)
{
	test_table();
	test_view();
	test_screens();
	test_keys();
	test_old();
	test_roles();
	test_aqui();
	test_texte();
	printf("abTeamTest: %d checks, %d failures\n", checks, fails);
	return fails != 0;
}
