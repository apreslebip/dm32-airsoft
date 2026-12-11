// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The radio's role and the position to the command post (core/ui/ab_ident.c, ab_cot.c, ab_cmd_screen.c): the pref
// byte's fields, the Cursor on Target event, and the keys of Identité and Position au commandement on the UI simulator.
// The GPS and the data service are this test's (CONFIG_AB_POSITION): the position sent on the card chosen, PTT
// taken there and given back
#include <stdio.h>
#include <string.h>
#include "sim/ui_sim.h"
#include "ui/ui_app.h"
#include "ui/ab_cot.h"
#include "ui/ab_ident.h"
#include "ui/ab_pos.h"
#include "ui/ab_store.h"
#include "ui/ui_svc.h"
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
	// another radio's event read back: its role (the datagram, not NUL-terminated); not one of ours, none
	char role[24];
	n = ab_cot_build(ev, sizeof ev, &c);
	CHECK(ab_cot_role((const uint8_t *)ev, n, role, sizeof role) && strcmp(role, "Medic") == 0);
	CHECK(ab_role_atak(role) == ab_role_find("MED") && ab_role_atak("Cook") < 0);
	char small[4];
	CHECK(ab_cot_role((const uint8_t *)ev, n, small, sizeof small) && strcmp(small, "Med") == 0);
	CHECK(!ab_cot_role((const uint8_t *)ev, n - 60, role, sizeof role));	// cut before its role
	CHECK(!ab_cot_role((const uint8_t *)"<event uid=\"x\"/>", 17, role, sizeof role));
	CHECK(!ab_cot_role((const uint8_t *)ev + 1, n - 1, role, sizeof role));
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
	// Identité, Nom: Up from the first roles selects the name, OK types it (* erases, the same key again the next
	// letter), OK writes the radio name and returns with "Nom : X"; Back leaves it; the codeplug keeps 8 letters
#define IDNOM	"right 8 down down down down down ok up expect:screen=ab-identite ok expect:screen=ab-idnom "
	char nm[17];
	ab_pref_set(AB_PREF_IDENT, 0);
	if (go(IDNOM "quick quick quick quick quick quick 2 2 wait:1000 4 ok expect:screen=ab-identite "
	       "expect:toast=Nom_:_BG", &st)) {
		ui_svc_name_get(UI_NAME_RADIO, nm);
		CHECK(strcmp(nm, "BG") == 0);
	}
	if (go(IDNOM "5 back expect:screen=ab-identite", &st)) {
		ui_svc_name_get(UI_NAME_RADIO, nm);
		CHECK(strcmp(nm, "Q0TEST") == 0);
	}
	if (go(IDNOM "2 3 4 5 6 7 8 9 0 ok expect:screen=ab-identite", &st)) {
		ui_svc_name_get(UI_NAME_RADIO, nm);
		CHECK(strcmp(nm, "Q0TESTAD") == 0);
	}
	// Position: OK on Partager turns it on, OK on Rythme moves it on
	ab_pref_set(AB_PREF_IDENT, 0);
	if (go("right 3 ok down down ok", &st))
		CHECK(ab_pos_on() && ab_pos_rate() == AB_RATE_5MIN && strcmp(st.screen, "ab-cmd") == 0);
	// La position part par: B without the dual watch has no channel (not DMR): refused, A kept
	if (go("right 3 down ok down ok", &st))
		CHECK(ab_pos_card() == 'A' && strcmp(st.screen, "ab-cmdc") == 0);
	ab_pref_set(AB_PREF_IDENT, 0);
}

#if CONFIG_AB_POSITION
// The GPS and the data service, as this test needs them: a fix (or none), and one datagram at a time that goes on
// air (OK) a few looks after it is queued. Each send notes where PTT was and the channel the radio was on
#include "dmr/dmr_data_api.h"
#include "position/position.h"
#include "ui/ui_nav.h"
#include "ui/ui_screens.h"

static bool fix_on = true;
static int sends, looks;
static dmr_req_state_t udp = DMR_REQ_OK;
static uint8_t send_sel;
static uint32_t send_hz, send_dst;

uint8_t position_fix(position_fix_t *out, uint32_t now_ms)
{
	(void)now_ms;
	memset(out, 0, sizeof *out);
	out->lat = 488566000;
	out->lon = -23522000;
	return fix_on ? POSITION_SRC_GPS : POSITION_SRC_NONE;
}

uint8_t position_report(position_fix_t *out, uint32_t *err_m, uint32_t now_ms)
{
	*err_m = 4;
	return position_fix(out, now_ms);
}

bool position_utc_fields(uint32_t *date_ddmmyy, uint32_t *utc_hms, uint32_t now_ms)
{
	(void)now_ms;
	*date_ddmmyy = 101226u;
	*utc_hms = 133200u;
	return fix_on;
}

bool dmr_data_send_udp(uint32_t dst, bool group, uint16_t src_port, uint16_t dst_port, const uint8_t *payload,
		       size_t len)
{
	(void)group, (void)src_port, (void)dst_port, (void)payload, (void)len;
	if (udp == DMR_REQ_QUEUED || udp == DMR_REQ_SENDING)
		return false;
	sends++;
	looks = 0;
	send_sel = ui_st.dual.on ? ui_st.dual.sel : 0;
	send_hz = ui_view()->ch.rx_hz;
	send_dst = dst;
	udp = DMR_REQ_QUEUED;
	return true;
}

dmr_req_state_t dmr_data_udp_state(void)
{
	if (udp == DMR_REQ_QUEUED && ++looks >= 3)
		udp = DMR_REQ_OK;
	return udp;
}

bool dmr_data_udp_cancel(void)
{
	bool was = udp == DMR_REQ_QUEUED;
	if (was)
		udp = DMR_REQ_FAILED;
	return was;
}

static bool more(const char *path, ui_app_status_t *st)
{
	char buf[300], err[300];
	snprintf(buf, sizeof buf, "%s", path);
	if (!sim_run(buf, err, sizeof err)) {
		printf("FAIL '%s': %s\n", path, err);
		fails++;
		return false;
	}
	ui_app_status(st);
	return true;
}

// Dual watch on from Home, B a DMR channel of the first zone on another frequency than A's, PTT on A
static bool dual_a(void)
{
	char err[300], w[] = "wait:500";
	sim_reset(sim_geom_find("240x320i10x5"), SIM_MAP_M);
	for (uint16_t k = 0; k < 16; k++) {
		ui_dual_ref_t b = { false, 0, k };
		if (!ui_dual_start(&b))
			continue;
		if (ui_st.dual.pane[1].mode == RADIO_MODE_DMR && ui_st.dual.pane[1].target[0] &&
		    ui_st.dual.pane[1].rx_hz != ui_st.dual.pane[0].rx_hz) {
			ui_dual_select(0);
			return sim_run(w, err, sizeof err) && ui_st.dual.on && ui_st.dual.sel == 0;
		}
		ui_dual_stop();
	}
	printf("FAIL no DMR channel for B\n");
	fails++;
	return false;
}

static void pos_set(bool on, char card)
{
	ab_pref_set(AB_PREF_IDENT, 0);
	ab_pos_reset();
	ab_pos_set_card(card);
	ab_pos_set_on(on);
	sends = 0;
	udp = DMR_REQ_OK;
}

// The position goes on the card chosen: B while PTT is on A, PTT taken to B for the send and given back to A, never
// while the user transmits
static void test_on_b(void)
{
	ui_app_status_t st;
	fix_on = true;
	if (dual_a()) {
		uint32_t hz_a = ui_st.dual.pane[0].rx_hz, hz_b = ui_st.dual.pane[1].rx_hz;
		pos_set(true, 'B');
		if (more("wait:6000", &st)) {
			CHECK(sends == 1 && send_sel == 1 && send_dst != 0);	// sent with PTT on B
			CHECK(send_hz == hz_b);					// on B's channel
			CHECK(!ab_pos_borrowing() && ui_st.dual.on && ui_st.dual.sel == 0);	// PTT back on A
		}
		// not again before it is due (2 minutes, standing still)
		if (more("wait:60000", &st))
			CHECK(sends == 1 && ui_st.dual.sel == 0);
		(void)hz_a;
	}
	// on A, PTT on A: sent there, PTT left alone
	if (dual_a()) {
		uint32_t hz_a = ui_st.dual.pane[0].rx_hz;
		pos_set(true, 'A');
		if (more("wait:6000", &st))
			CHECK(sends == 1 && send_sel == 0 && send_hz == hz_a && ui_st.dual.sel == 0 && !ab_pos_borrowing());
	}
	// due while the user talks on A: PTT stays on A until the transmission ends, then it goes on B and comes back
	if (dual_a()) {
		pos_set(true, 'B');
		fix_on = false;
		if (more("pttdown", &st)) {
			fix_on = true;
			if (more("wait:5000", &st))
				CHECK(sends == 0 && ui_st.dual.sel == 0 && !ab_pos_borrowing());
			if (more("pttup wait:6000", &st))
				CHECK(sends == 1 && send_sel == 1 && ui_st.dual.sel == 0 && !ab_pos_borrowing());
		}
	}
	fix_on = true;
	ab_pos_reset();
	ab_pref_set(AB_PREF_IDENT, 0);
}
#endif

// A qui: PTT on a row talks to it and keeps it after the transmission, past the reply window, as OK does (the
// simulator's aquiItems a())
static void test_aqui_ptt(void)
{
	ui_app_status_t st;
	uint32_t ok_to = 0, ptt_to = 0, first = 0;
	if (go("wait:200", &st))
		first = ui_view()->dmr.target_id;
	if (go("left 3 ok expect:screen=ab-aqui down ptt wait:1000 expect:screen=home wait:30000", &st))
		ptt_to = ui_view()->dmr.target_id;
	if (go("left 3 ok expect:screen=ab-aqui down ok expect:screen=home", &st))
		ok_to = ui_view()->dmr.target_id;
	CHECK(ok_to != 0 && ok_to != first && ptt_to == ok_to);
}

int main(void)
{
	test_prefs();
	test_cot();
	test_ptt();
	test_moved();
	test_keys();
	test_aqui_ptt();
#if CONFIG_AB_POSITION
	test_on_b();
#endif
	printf("abPosTest: %d checks, %d failures\n", checks, fails);
	return fails != 0;
}
