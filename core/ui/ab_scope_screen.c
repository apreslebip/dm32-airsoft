// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scope on the radio: the PMR446 window as the simulator has it, a cursor the knob moves over its 24 steps of
// 12.5 kHz. The radio has no sweep the UI can run (stepping the receiver from here would retune what the user hears),
// so the bars stay empty and the screen says so; the cursor's S-meter shows the signal when the radio listens on the
// cursor's frequency. OK puts A (the VFO) on it and returns Home, P1 (note it) isn't on the radio yet
#include <stdio.h>
#include <string.h>
#include "ab_scope.h"
#include "ui_nav.h"
#include "ui_screens.h"

#define FIRST_HZ	445956250u	// the window's first step (simulator: 445.956)
#define STEP_HZ		12500u
#define PMR1_HZ		446006250u

static uint8_t mk;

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
	// the signal there, when the receiver is on that frequency
	uint32_t d = v->ch.rx_hz > hz ? v->ch.rx_hz - hz : hz - v->ch.rx_hz;
	if (d < STEP_HZ / 2u && v->state == RS_RX)
		m.smeter = meter(v->rssi_dbm);
	ab_scope_draw(&m);
}

static void enter(void)
{
	mk = 10;
	ui_toast("Pas encore sur la radio");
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
			radio_req_vfo(true);
			radio_req_vfo_set(hz);
			ui_go_home();
			snprintf(msg, sizeof msg, "A sur %lu.%03lu", (unsigned long)(hz / 1000000u),
				 (unsigned long)(hz / 1000u % 1000u));
			ui_toast(msg);
		}
		return true;
	case ACT_NAV_LEFT:	// P1: note the frequency
		if (ev->gesture == GESTURE_PRESS)
			ui_toast("Pas encore sur la radio");
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_APPS, 0);
		return true;
	case ACT_NAV_UP:
	case ACT_NAV_DOWN:
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_scope_screen = {
	.name = "ab-scope", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
