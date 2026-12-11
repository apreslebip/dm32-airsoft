// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scope on the radio: the PMR446 window as the simulator has it, a cursor the knob moves over its 24 steps of
// 12.5 kHz. The bars are the receiver's sweep of the window (radio_req_sweep, CONFIG_SWEEP): the channel receiver
// steps over it, muted, and A comes back when the screen goes. Each redraw renews the sweep; Back and the apps menu
// stop it at once, and a screen left any other way (long Back to Home) stops being drawn, so the radio core ends the
// sweep alone 3 s later (SWEEP_KEEP_MS). OK puts A (the VFO) on the cursor and returns Home, P1 notes the cursor's
// frequency (ab_store.h). Without CONFIG_SWEEP the bars stay empty and the cursor's S-meter shows the signal only when
// the radio listens on the cursor's frequency
#include <stdio.h>
#include <string.h>
#include "ab_scope.h"
#include "ab_store.h"
#include "ui_nav.h"
#include "ui_screens.h"

#define FIRST_HZ	445956250u	// the window's first step (simulator: 445.956)
#define STEP_HZ		12500u
#define PMR1_HZ		446006250u

static uint8_t mk;
#if CONFIG_SWEEP
static bool refused_shown;
#endif

// The toast's frequency, in kHz, as the simulator's (445.956 + step * 0.0125).toFixed(3) gives it for each step
static const uint32_t TOAST_KHZ[AB_SCOPE_BARS] = {
	445956, 445969, 445981, 445994, 446006, 446019, 446031, 446043, 446056, 446069, 446081, 446094,
	446106, 446119, 446131, 446144, 446156, 446168, 446181, 446194, 446206, 446219, 446231, 446244,
};

static uint32_t cursor_hz(void)
{
	return FIRST_HZ + STEP_HZ * mk;
}

static uint8_t meter(int16_t dbm)
{
	if (dbm == 0 || dbm <= -120)
		return 0;
	int n = (dbm + 120) * 16 / 60;
	return (uint8_t)(n > 16 ? 16 : n);
}

#if CONFIG_SWEEP
// A reading as a bar: -130 dBm at the foot, -50 dBm 72 px high (the simulator's tallest), at least 2 px once read
static uint8_t bar(int8_t dbm)
{
	if (dbm == RADIO_SWEEP_NONE)
		return 0;
	int h = (dbm + 130) * 72 / 80;
	return (uint8_t)(h < 2 ? 2 : h > 84 ? 84 : h);
}

static void sweep_ask(void)
{
	radio_req_sweep(FIRST_HZ, STEP_HZ, AB_SCOPE_BARS);
}
#endif

static void sweep_stop(void)
{
#if CONFIG_SWEEP
	radio_req_sweep(0, 0, 0);
#endif
}

static void draw(void)
{
	static ab_scope_t m;
	const radio_view_t *v = ui_view();
	memset(&m, 0, sizeof m);
	snprintf(m.band, sizeof m.band, "UHF");
	m.center_hz = 446100000u;
	m.mk = mk;
	snprintf(m.left, sizeof m.left, "PMR 1");
	snprintf(m.right, sizeof m.right, "PMR 16");
	uint32_t hz = cursor_hz();
	m.cursor_hz = hz;
	int ch = hz >= PMR1_HZ - STEP_HZ / 2u ? (int)((hz - PMR1_HZ + STEP_HZ / 2u) / STEP_HZ) + 1 : 0;
	if (ch >= 1 && ch <= 16)
		snprintf(m.cursor, sizeof m.cursor, "Curseur · PMR %d", ch);
	else
		snprintf(m.cursor, sizeof m.cursor, "Curseur");
#if CONFIG_SWEEP
	static radio_sweep_view_t s;
	radio_get_sweep(&s);
	if (s.state == RSWEEP_LEVEL && s.start_hz == FIRST_HZ && s.step_hz == STEP_HZ && s.count == AB_SCOPE_BARS) {
		for (int k = 0; k < AB_SCOPE_BARS; k++)
			m.bars[k] = bar(s.dbm[k]);
		if (s.dbm[mk] != RADIO_SWEEP_NONE)
			m.smeter = meter(s.dbm[mk]);
	} else if (s.state == RSWEEP_REFUSED && !refused_shown) {
		refused_shown = true;
		ui_toast("Radio occupée");
	}
	sweep_ask();		// renewed at every redraw: the sweep lasts as long as the screen is drawn
	(void)v;
#else
	// the signal there, when the receiver is on that frequency
	uint32_t d = v->ch.rx_hz > hz ? v->ch.rx_hz - hz : hz - v->ch.rx_hz;
	if (d < STEP_HZ / 2u && v->state == RS_RX)
		m.smeter = meter(v->rssi_dbm);
#endif
	ab_scope_draw(&m);
}

static void enter(void)
{
	mk = 10;
#if CONFIG_SWEEP
	refused_shown = false;
	sweep_ask();
#else
	ui_toast("Analyse absente de cette version");
#endif
}

static bool key(const input_event_t *ev)
{
	static char msg[32];
	switch (ev->action) {
	case ACT_ENC_STEP:
		if (ev->value > 0 && mk < 23)
			mk++;
		else if (ev->value < 0 && mk > 0)
			mk--;
		return true;
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS) {
			uint32_t hz = cursor_hz();
			radio_req_vfo(true);	// ends the sweep: the receiver goes to A, then A to the cursor
			radio_req_vfo_set(hz);
			ui_go_home();
			uint32_t khz = TOAST_KHZ[mk % AB_SCOPE_BARS];
			snprintf(msg, sizeof msg, "A sur %lu.%03lu", (unsigned long)(khz / 1000u), (unsigned long)(khz % 1000u));
			ui_toast(msg);
		}
		return true;
	case ACT_NAV_LEFT:	// P1: note the frequency
		if (ev->gesture == GESTURE_PRESS) {
			if (ab_note_add(cursor_hz(), 0, "")) {
				snprintf(msg, sizeof msg, "Noté · n° %u", (unsigned)ab_note_count());
				ui_toast(msg);
			} else {
				ui_toast("Pas de place pour la note");
			}
		}
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS) {
			sweep_stop();
			ui_go_apps(6);
		}
		return true;
	case ACT_NAV_UP:
	case ACT_NAV_DOWN:
		return true;
	case ACT_BACK:
		if (ev->gesture == GESTURE_PRESS)
			sweep_stop();
		return false;
	default:
		return false;
	}
}

const ui_scr_def_t ab_scope_screen = {
	.name = "ab-scope", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
