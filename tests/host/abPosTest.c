// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The radio's role and the position to the command post (core/ui/ab_ident.c, ab_cot.c, ab_cmd_screen.c): the pref
// byte's fields, the Cursor on Target event, and the keys of Identité and Position au commandement on the UI simulator.
// Nothing is sent: the simulator has no GPS
#include <stdio.h>
#include <string.h>
#include "sim/ui_sim.h"
#include "ui/ui_app.h"
#include "ui/ab_cot.h"
#include "ui/ab_ident.h"
#include "ui/ab_pos.h"
#include "ui/ab_store.h"
#include "config.h"

static int checks, fails;

#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static void test_prefs(void)
{
	ab_pref_set(AB_PREF_IDENT, 0);
	// a byte never set: Opérateur, off, A, every 2 minutes (the simulator's start)
	CHECK(ab_ident_role() == 0 && !ab_pos_on() && ab_pos_card() == 'A' && ab_pos_rate() == AB_RATE_2MIN);
	ab_ident_set_role(4);
	ab_pos_set_on(true);
	ab_pos_set_card('B');
	ab_pos_set_rate(AB_RATE_PTT);
	CHECK(ab_ident_role() == 4 && ab_pos_on() && ab_pos_card() == 'B' && ab_pos_rate() == AB_RATE_PTT);
	ab_pos_set_rate(AB_RATE_1MIN);
	ab_ident_set_role(7);
	CHECK(ab_ident_role() == 7 && ab_pos_on() && ab_pos_card() == 'B' && ab_pos_rate() == AB_RATE_1MIN);
	CHECK(strcmp(ab_roles[ab_role_find("MED")].atak, "Medic") == 0 && ab_role_find("CHEF") < 0);
	ab_pref_set(AB_PREF_IDENT, 0);
}

static void test_cot(void)
{
	char ev[400];
	ab_cot_t c = { 2080001u, "JM", "Medic", 488566000, -23522000, 4, 311226u, 235500u };
	size_t n = ab_cot_build(ev, sizeof ev, &c);
	CHECK(n > 0 && n <= 360 && strlen(ev) == n);
	CHECK(strstr(ev, "uid=\"FieldDM-2080001\"") != NULL);
	CHECK(strstr(ev, "time=\"2026-12-31T23:55:00Z\"") != NULL);
	CHECK(strstr(ev, "stale=\"2027-01-01T00:05:00Z\"") != NULL);	// 10 minutes on, into the next year
	CHECK(strstr(ev, "lat=\"48.8566000\" lon=\"-2.3522000\"") != NULL);
	CHECK(strstr(ev, "ce=\"4\"") != NULL && strstr(ev, "callsign=\"JM\"") != NULL);
	CHECK(strstr(ev, "role=\"Medic\"") != NULL);
	// a name with XML in it, no name, a time that isn't one, no room
	ab_cot_t d = c;
	d.callsign = "A<B&\"C";
	CHECK(ab_cot_build(ev, sizeof ev, &d) > 0 && strstr(ev, "callsign=\"A_B__C\"") != NULL);
	d.callsign = "";
	CHECK(ab_cot_build(ev, sizeof ev, &d) > 0 && strstr(ev, "callsign=\"ID 2080001\"") != NULL);
	d.date = 0;
	CHECK(ab_cot_build(ev, sizeof ev, &d) == 0);
	CHECK(ab_cot_build(ev, 100, &c) == 0);
}

// Au PTT: the end of the user's transmission makes it due; the end of the radio's own (tx_auto: our datagram, an ACK)
// doesn't, so a send never calls the next one
static void test_ptt(void)
{
	ab_pos_reset();
	uint32_t t = 100000u;
	CHECK(!ab_pos_due(AB_RATE_PTT, t, true, 0, 0));
	ab_pos_see_tx(true, false);
	ab_pos_see_tx(false, false);
	CHECK(ab_pos_due(AB_RATE_PTT, t, true, 0, 0));
	ab_pos_asked(t, 0, 0);
	// the datagram on air, then done
	ab_pos_see_tx(true, true);
	ab_pos_see_tx(false, false);
	ab_pos_done(true, t + 2000u);
	for (uint32_t s = 2000u; s <= 600000u; s += 1000u)
		CHECK(!ab_pos_due(AB_RATE_PTT, t + s, true, 0, 0));
	// voice straight into a datagram: the voice's end counts
	ab_pos_see_tx(true, false);
	ab_pos_see_tx(true, true);
	CHECK(ab_pos_due(AB_RATE_PTT, t + 700000u, true, 0, 0));
	// a failed send is tried again (10 s on), a sent one isn't
	ab_pos_asked(t + 700000u, 0, 0);
	ab_pos_done(false, t + 702000u);
	CHECK(!ab_pos_due(AB_RATE_PTT, t + 705000u, true, 0, 0) && ab_pos_due(AB_RATE_PTT, t + 711000u, true, 0, 0));
	ab_pos_reset();
}

// Every 2 minutes: standing still (a fix wandering under 15 m) sends at the period only; moving 15 m sends again, not
// before 30 s; the timers across the tick counter's wrap
static void test_moved(void)
{
	ab_pos_reset();
	const int32_t lat = 488566000, lon = -23522000;
	uint32_t t = 0xFFFF0000u;	// 65 s before the wrap
	CHECK(ab_pos_due(AB_RATE_2MIN, t, true, lat, lon));
	ab_pos_asked(t, lat, lon);
	ab_pos_done(true, t + 1000u);
	int sends = 0;
	for (uint32_t s = 1000u; s < 120000u; s += 1000u) {
		// jitter: up to 10 m north, 6.6 m east (1e-7 degree: 0.011 m)
		int32_t j = (int32_t)((s / 1000u) % 10u);
		if (ab_pos_due(AB_RATE_2MIN, t + s, true, lat + j * 100, lon + j * 100))
			sends++;
	}
	CHECK(sends == 0);
	CHECK(ab_pos_due(AB_RATE_2MIN, t + 120000u, true, lat, lon));
	// 20 m north: not before 30 s, then due
	ab_pos_asked(t + 120000u, lat, lon);
	ab_pos_done(true, t + 121000u);
	CHECK(!ab_pos_due(AB_RATE_2MIN, t + 140000u, true, lat + 1800, lon));
	CHECK(ab_pos_due(AB_RATE_2MIN, t + 150000u, true, lat + 1800, lon));
	CHECK(!ab_pos_due(AB_RATE_2MIN, t + 150000u, false, 0, 0));
	ab_pos_reset();
}

static bool go(const char *path, ui_app_status_t *st)
{
	char buf[200], err[300];
	sim_reset(sim_geom_find("240x320i10x5"), SIM_MAP_M);
	snprintf(buf, sizeof buf, "%s", path);
	if (!sim_run(buf, err, sizeof err)) {
		printf("FAIL '%s': %s\n", path, err);
		fails++;
		return false;
	}
	ui_app_status(st);
	return true;
}

static void test_keys(void)
{
	ui_app_status_t st;
	ab_pref_set(AB_PREF_IDENT, 0);
	// Identité: Down moves by 4 on the grid, OK keeps the role; Back leaves it kept
	if (go("right 8 down down down down down ok down ok back", &st))
		CHECK(ab_ident_role() == 4 && strcmp(st.screen, "ab-reglages") == 0);
	// Up and Down go round the two rows; the grid opens on the role kept
	if (go("right 8 down down down down down ok up up ok", &st))
		CHECK(ab_ident_role() == 4);
	// Position: OK on Partager turns it on, OK on Rythme moves it on
	ab_pref_set(AB_PREF_IDENT, 0);
	if (go("right 3 ok down down ok", &st))
		CHECK(ab_pos_on() && ab_pos_rate() == AB_RATE_5MIN && strcmp(st.screen, "ab-cmd") == 0);
	// La position part par: B without the dual watch has no channel (not DMR): refused, A kept
	if (go("right 3 down ok down ok", &st))
		CHECK(ab_pos_card() == 'A' && strcmp(st.screen, "ab-cmdc") == 0);
	ab_pref_set(AB_PREF_IDENT, 0);
}

int main(void)
{
	test_prefs();
	test_cot();
	test_ptt();
	test_moved();
	test_keys();
	printf("abPosTest: %d checks, %d failures\n", checks, fails);
	return fails != 0;
}
