// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Radio FM on the radio: broadcast FM is the VFO tuned into the broadcast receiver's range
// (docs/spec/airband-and-broadcast.md 4). Opening it puts A on the VFO at the last station (the band's start the
// first time); the digits type a frequency (985 is 98.5, 1011 is 101.1), Back first clears what was typed and then
// gives A back the channel or VFO frequency it had.
//
// OK (Chercher) goes round the band with the receiver's own seek (radio_req_bcast_seek, CONFIG_SWEEP), one station at a
// time from where the radio is, and keeps the AB_STATIONS_MAX strongest as the stations (ab_store.h; a list of this
// screen's own while the store keeps none). The knob then goes from station to station, the line under the title
// says which of them this is ("4 / 8") and the stations either side show under the dial; with no stations it steps
// the VFO by the broadcast step. The receiver's chip doesn't pass station names (RDS) to the radio core
// (hal_bcast.h has no call for them), so the line shows the signal and the stereo pilot instead of a name
#include <stdio.h>
#include <string.h>
#include "ab_fm.h"
#include "ab_store.h"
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

// The stations: the store's, else the last search's here
static uint32_t own[AB_STATIONS_MAX];
static uint8_t own_n;

static uint8_t st_count(void)
{
	uint8_t n = ab_station_count();
	return n != 0 ? n : own_n;
}

static uint32_t st_get(uint8_t i)
{
	return ab_station_count() != 0 ? ab_station_get(i) : i < own_n ? own[i] : 0;
}

// The station hz is on (within 50 kHz), -1 if none
static int st_at(uint32_t hz)
{
	for (uint8_t i = 0; i < st_count(); i++) {
		uint32_t s = st_get(i);
		if ((s > hz ? s - hz : hz - s) < 50000u)
			return i;
	}
	return -1;
}

// The station after (dir 1) or before (-1) hz, round the list
static uint32_t st_next(uint32_t hz, int dir)
{
	uint8_t n = st_count();
	if (n == 0)
		return 0;
	int at = st_at(hz);
	if (at >= 0)
		return st_get((uint8_t)((at + n + dir) % n));
	if (dir > 0) {
		for (uint8_t i = 0; i < n; i++)
			if (st_get(i) > hz)
				return st_get(i);
		return st_get(0);
	}
	for (int i = n - 1; i >= 0; i--)
		if (st_get((uint8_t)i) < hz)
			return st_get((uint8_t)i);
	return st_get((uint8_t)(n - 1u));
}

#if CONFIG_SWEEP
// The search: each seek's stop, until the receiver has gone round the band from where it started
#define FOUND_MAX	40
#define SEEK_WAIT_MS	8000u	// a seek that never reports: the search ends
static bool searching;
static uint32_t from_hz, prev_hz;
static bool wrapped;
static uint16_t seeks_seen;
static uint32_t asked_ms;
static uint32_t found[FOUND_MAX];
static int16_t found_dbm[FOUND_MAX];
static uint8_t found_n;
static radio_sweep_view_t sv;

static void seek(void)
{
	asked_ms = ui_st.now_ms;
	radio_req_bcast_seek(true);
}

static void search_start(void)
{
	const radio_view_t *v = ui_view();
	if (!v->bcast || !v->vfo) {
		ui_toast("Pas de récepteur FM");
		return;
	}
	radio_get_sweep(&sv);
	searching = true;
	from_hz = prev_hz = v->ch.rx_hz;
	wrapped = false;
	found_n = 0;
	seeks_seen = sv.seeks;
	seek();
}

// The strongest AB_STATIONS_MAX become the stations, the receiver goes to the first
static void search_end(void)
{
	static char msg[32];
	searching = false;
	while (found_n > AB_STATIONS_MAX) {
		uint8_t weak = 0;
		for (uint8_t i = 1; i < found_n; i++)
			if (found_dbm[i] < found_dbm[weak])
				weak = i;
		found[weak] = found[found_n - 1u];
		found_dbm[weak] = found_dbm[found_n - 1u];
		found_n--;
	}
	if (found_n == 0) {
		ui_toast("Aucune station trouvée");
		return;
	}
	while (ab_station_count() != 0)
		ab_station_delete(0);
	own_n = 0;
	for (uint8_t i = 0; i < found_n; i++) {
		ab_station_add(found[i]);
		uint8_t at = own_n++;	// own list in frequency order, for a store that keeps none
		while (at > 0 && own[at - 1u] > found[i]) {
			own[at] = own[at - 1u];
			at--;
		}
		own[at] = found[i];
	}
	last_hz = st_get(0);
	radio_req_vfo_set(last_hz);
	snprintf(msg, sizeof msg, "%u stations trouvées", (unsigned)found_n);
	ui_toast(msg);
}

// Every redraw while searching: a seek that has stopped gives its station, and the next one starts
static void search_follow(void)
{
	radio_get_sweep(&sv);
	if (sv.seeks == seeks_seen) {
		if (ui_st.now_ms - asked_ms >= SEEK_WAIT_MS)
			search_end();
		return;
	}
	seeks_seen = sv.seeks;
	uint32_t hz = sv.seek_hz;
	if (!sv.seek_found) {
		search_end();
		return;
	}
	if (hz <= prev_hz)
		wrapped = true;		// past the top, from the bottom again
	bool round = wrapped && hz > from_hz;	// back past where it started (a station there was taken)
	bool seen = false;
	for (uint8_t i = 0; i < found_n; i++)
		seen = seen || found[i] == hz;
	if (!seen && !round && found_n < FOUND_MAX) {
		found[found_n] = hz;
		found_dbm[found_n++] = sv.seek_dbm;
	}
	prev_hz = hz;
	if (round || seen || found_n >= FOUND_MAX)
		search_end();
	else
		seek();
}
#endif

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
#if CONFIG_SWEEP
	if (searching)
		search_follow();
#endif
	uint32_t hz = v->vfo ? v->ch.rx_hz : last_hz;
	if (v->vfo && radio_bcast_band(hz))
		last_hz = hz;
	uint32_t step = v->vfo_step_hz != 0 ? v->vfo_step_hz : 100000u;
	mhz(m.freq, sizeof m.freq, hz);
	uint8_t n = st_count();
	int at = st_at(hz);
	mhz(m.prev, sizeof m.prev, n != 0 ? st_next(hz, -1) : hz - step);
	mhz(m.next, sizeof m.next, n != 0 ? st_next(hz, 1) : hz + step);
	bool stereo = false;
#if CONFIG_SWEEP
	if (!searching)
		radio_get_sweep(&sv);
	stereo = sv.stereo;
#endif
	if (!radio_bcast_capable() || v->bcast_fault)
		snprintf(m.sub_l, sizeof m.sub_l, "Pas de récepteur FM");
#if CONFIG_SWEEP
	else if (searching)
		snprintf(m.sub_l, sizeof m.sub_l, "Recherche · %u trouvées", (unsigned)found_n);
#endif
	else if (v->bcast && v->rssi_dbm != 0)
		snprintf(m.sub_l, sizeof m.sub_l, "%d dBm%s", v->rssi_dbm, stereo ? " · stéréo" : "");
	else
		snprintf(m.sub_l, sizeof m.sub_l, "Radio FM");
	if (typed[0])	// the digits typed so far, until they make a frequency
		snprintf(m.sub_r, sizeof m.sub_r, "%s_", typed);
	else if (at >= 0)
		snprintf(m.sub_r, sizeof m.sub_r, "%d / %u", at + 1, (unsigned)n);
	ab_fm_draw(&m);
}

// A as it was: its VFO frequency, and its channel. Home calls it too, as Back held skips this screen's keys.
void ab_fm_leave(void)
{
#if CONFIG_SWEEP
	searching = false;
#endif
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
		last_hz = st_count() != 0 ? st_get(0) : BAND_LO_HZ;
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
#if CONFIG_SWEEP
	if (searching && press && ev->action != ACT_ENC_STEP) {
		searching = false;	// any key ends the search where the receiver is
		if (ev->action != ACT_BACK && ev->action != ACT_NAV_RIGHT)
			return true;
	}
#endif
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
		if (press)
			digit((char)('0' + (ev->action - ACT_DIGIT_0)));
		return true;
	}
	switch (ev->action) {
	case ACT_ENC_STEP: {
		typed[0] = 0;
		const radio_view_t *v = ui_view();
		uint32_t to = st_count() != 0 && v->vfo ? st_next(v->ch.rx_hz, ev->value > 0 ? 1 : -1) : 0;
		if (to != 0) {
			last_hz = to;
			radio_req_vfo_set(to);
		} else {
			radio_req_vfo_step(ev->value > 0 ? 1 : -1);
		}
		return true;
	}
	case ACT_QUICK:		// *: one digit back
		if (press && typed[0])
			typed[strlen(typed) - 1] = 0;
		return true;
	case ACT_SELECT:	// search the stations
		if (press) {
#if CONFIG_SWEEP
			search_start();
#else
			ui_toast("Pas encore sur la radio");
#endif
		}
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
