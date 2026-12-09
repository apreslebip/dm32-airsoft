// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Radio FM on the radio: broadcast FM is the VFO tuned into the broadcast receiver's range
// (docs/spec/airband-and-broadcast.md 4). Opening it puts A on the VFO at the last station (the band's start the
// first time); the knob steps the VFO by the broadcast step, the digits type a frequency (985 is 98.5, 1011 is
// 101.1), Back first clears what was typed and then gives A back the channel or VFO frequency it had. The receiver
// has no seek and no station names here: OK (search) isn't on the radio yet, and the line under the title shows
// the signal
#include <stdio.h>
#include <string.h>
#include "ab_fm.h"
#include "radio/radio_bcast.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define BAND_LO_HZ	87500000u
#define BAND_HI_HZ	108000000u

static uint32_t last_hz;		// the last station, kept for the next time
static bool was_vfo;			// what A had before, given back on Back
static uint32_t was_hz;
static bool on;				// A is ours until ab_fm_leave() gives it back
static char typed[5];

static void mhz(char *d, size_t n, uint32_t hz)
{
	uint32_t t = (hz + 50000u) / 100000u;	// tenths of a MHz
	snprintf(d, n, "%lu.%lu", (unsigned long)(t / 10u), (unsigned long)(t % 10u));
}

static void draw(void)
{
	ab_fm_t m;
	const radio_view_t *v = ui_view();
	memset(&m, 0, sizeof m);
	uint32_t hz = v->vfo ? v->ch.rx_hz : last_hz;
	if (v->vfo && radio_bcast_band(hz))
		last_hz = hz;
	uint32_t step = v->vfo_step_hz != 0 ? v->vfo_step_hz : 100000u;
	mhz(m.freq, sizeof m.freq, hz);
	mhz(m.prev, sizeof m.prev, hz - step);
	mhz(m.next, sizeof m.next, hz + step);
	if (!radio_bcast_capable() || v->bcast_fault)
		snprintf(m.sub_l, sizeof m.sub_l, "Pas de récepteur FM");
	else if (v->bcast && v->rssi_dbm != 0)
		snprintf(m.sub_l, sizeof m.sub_l, "Signal %d dBm", v->rssi_dbm);
	else
		snprintf(m.sub_l, sizeof m.sub_l, "Radio FM");
	if (typed[0])	// the digits typed so far, until they make a frequency
		snprintf(m.sub_r, sizeof m.sub_r, "%s_", typed);
	ab_fm_draw(&m);
}

// A as it was: its VFO frequency, and its channel. Home calls it too, as Back held skips this screen's keys.
void ab_fm_leave(void)
{
	if (!on)
		return;
	on = false;
	if (was_hz != 0)
		radio_req_vfo_set(was_hz);
	if (!was_vfo)
		radio_req_vfo(false);
}

static void enter(void)
{
	const radio_view_t *v = ui_view();
	typed[0] = 0;
	if (on)
		return;		// back from the apps menu: A is already on the station, keep what it had before
	was_vfo = v->vfo;
	was_hz = v->ch.rx_hz;
	channel_t vfo;
	if (!v->vfo && ui_svc_vfo_get(v->vfo_index, &vfo))
		was_hz = vfo.rx_hz;	// the VFO's own frequency, given back with the channel
	if (!radio_bcast_capable()) {
		ui_toast("Pas de récepteur FM");
		return;
	}
	on = true;
	if (last_hz == 0)
		last_hz = BAND_LO_HZ;
	if (!v->vfo)
		radio_req_vfo(true);
	if (!v->vfo || !radio_bcast_band(v->ch.rx_hz))
		radio_req_vfo_set(last_hz);
}

// As the simulator: three digits make 98.5 when that is in the band, else a fourth makes 101.1
static void digit(char c)
{
	size_t n = strlen(typed);
	if (n >= 4)
		n = 0;
	typed[n++] = c;
	typed[n] = 0;
	if (n < 3)
		return;
	uint32_t tenths = 0;
	for (size_t i = 0; i < n; i++)
		tenths = tenths * 10u + (uint32_t)(typed[i] - '0');
	uint32_t hz = tenths * 100000u;
	if (n == 3 && hz < BAND_LO_HZ)
		return;		// 101 waits for its fourth digit
	typed[0] = 0;
	if (hz < BAND_LO_HZ || hz > BAND_HI_HZ || !radio_bcast_band(hz)) {
		ui_toast("Hors bande · 87.5 à 108 MHz");
		return;
	}
	last_hz = hz;
	radio_req_vfo_set(hz);
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS;
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
		if (press)
			digit((char)('0' + (ev->action - ACT_DIGIT_0)));
		return true;
	}
	switch (ev->action) {
	case ACT_ENC_STEP:
		typed[0] = 0;
		radio_req_vfo_step(ev->value > 0 ? 1 : -1);
		return true;
	case ACT_QUICK:		// *: one digit back
		if (press && typed[0])
			typed[strlen(typed) - 1] = 0;
		return true;
	case ACT_SELECT:	// search the stations
		if (press)
			ui_toast("Pas encore sur la radio");
		return true;
	case ACT_NAV_RIGHT:
		if (press)
			ui_push(SCR_AB_APPS, 0);
		return true;
	case ACT_NAV_UP:
	case ACT_NAV_DOWN:
		return true;
	case ACT_BACK:
		if (press && typed[0]) {
			typed[0] = 0;
			return true;
		}
		if (press)
			ab_fm_leave();
		return false;
	default:
		return false;
	}
}

const ui_scr_def_t ab_fm_screen = {
	.name = "ab-fm", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
