// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Copy on the radio. The radio has no frequency counter (no such call in hal_radio.h), so step 1 is a search with the
// receiver (radio_req_sweep, CONFIG_SWEEP): it sweeps the PMR446 channels, then the LPD433 ones, over and over, and a
// signal far above the rest of its window (a radio transmitting close by) is the one. Step 2 has the receiver try the
// CTCSS tones on that frequency while someone talks (radio_req_sweep_tone): its tone detector says which one matches,
// or none. Step 3 shows them: OK puts A (the VFO, FM) on them, P1 notes them, Up / Down search again. Each redraw
// renews the sweep (the screen redraws at least every second); Back and the apps menu stop it, a screen left any
// other way stops being drawn and the radio core gives A back 3 s later. Without CONFIG_SWEEP the screen stays on its
// first step and says so
#include <stdio.h>
#include <string.h>
#include "ab_copy.h"
#include "ab_store.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#if CONFIG_SWEEP
// The windows searched, one after the other: where a radio used on a game site transmits
typedef struct {
	uint32_t start_hz, step_hz;
	uint8_t count;
} window_t;
static const window_t windows[] = {
	{ 446006250u, 12500u, 16 },	// PMR446, channels 1-16
	{ 433075000u, 25000u, 69 },	// LPD433, channels 1-69
};
#define WINDOWS		(sizeof windows / sizeof windows[0])
#define COPY_MIN_DBM	(-85)	// a transmitter close by reads at least this...
#define COPY_OVER_DB	15	// ... and this much over the middle reading of its window

static uint8_t step, win;
static uint16_t passes_seen;
static bool fresh;		// the window was just asked for: its readings aren't ours yet
static bool refused_shown;
static uint32_t found_hz;
static uint16_t found_dhz;

static void restart(void)
{
	step = 1;
	win = 0;
	fresh = true;
	found_hz = 0;
	found_dhz = 0;
	refused_shown = false;
	radio_req_sweep_tone(0);	// stops any sweep, forgets a finished tone search
}

// The strongest step of a pass, when it stands out: its frequency, else 0
static uint32_t strongest(const radio_sweep_view_t *s)
{
	int8_t sorted[RADIO_SWEEP_MAX];
	uint8_t n = s->count, best = 0;
	for (uint8_t i = 0; i < n; i++) {
		sorted[i] = s->dbm[i];
		if (s->dbm[i] > s->dbm[best])
			best = i;
	}
	for (uint8_t i = 1; i < n; i++)		// insertion sort: at most 80
		for (uint8_t j = i; j > 0 && sorted[j - 1] > sorted[j]; j--) {
			int8_t t = sorted[j];
			sorted[j] = sorted[j - 1];
			sorted[j - 1] = t;
		}
	int mid = sorted[n / 2];
	int top = s->dbm[best];
	if (top == RADIO_SWEEP_NONE || top < COPY_MIN_DBM || top - mid < COPY_OVER_DB)
		return 0;
	return s->start_hz + s->step_hz * best;
}

// The search's progress, from what the radio core shows; called at every redraw
static int follow(void)
{
	static radio_sweep_view_t s;
	radio_get_sweep(&s);
	if (s.state == RSWEEP_REFUSED && !refused_shown) {
		refused_shown = true;	// transmitting, scanning: the search waits for the radio
		ui_toast("Radio occupée");
	}
	const window_t *w = &windows[win];
	if (step == 1) {
		bool ours = s.state == RSWEEP_LEVEL && s.start_hz == w->start_hz && s.step_hz == w->step_hz &&
			    s.count == w->count;
		if (ours && fresh) {
			fresh = false;
			passes_seen = s.passes;
		}
		if (ours && s.passes != passes_seen) {
			uint32_t hz = strongest(&s);
			if (hz != 0) {
				step = 2;
				found_hz = hz;
				radio_req_sweep_tone(hz);
				return 0;
			}
			win = (uint8_t)((win + 1u) % WINDOWS);	// nothing here: the next window
			fresh = true;
			w = &windows[win];
		}
		radio_req_sweep(w->start_hz, w->step_hz, w->count);
		// The bar: windows done this round and the steps read in this one, of all the steps
		unsigned all = 0, before = 0, read = 0;
		for (unsigned i = 0; i < WINDOWS; i++) {
			if (i < win)
				before += windows[i].count;
			all += windows[i].count;
		}
		if (ours && !fresh)
			for (uint8_t i = 0; i < w->count; i++)
				read += s.dbm[i] != RADIO_SWEEP_NONE;
		if (s.passes != passes_seen)
			read = 0;
		return (int)((before + read) * 1000u / all);
	}
	if (step == 2) {
		if (s.tone_done && s.tone_hz == found_hz) {
			step = 3;
			found_dhz = s.tone_dhz;
			radio_req_sweep_tone(0);	// the receiver back on A now
			return 0;
		}
		radio_req_sweep_tone(found_hz);
		return s.state == RSWEEP_TONE ? s.tones_tried * 1000 / 50 : 0;
	}
	return 0;
}
#endif

static void draw(void)
{
	ab_copy_t m;
	memset(&m, 0, sizeof m);
	m.step = 1;
#if CONFIG_SWEEP
	int pm = follow();
	m.step = step;
	m.permille = pm;
	m.hz = found_hz;
	if (found_dhz != 0)
		snprintf(m.ctcss, sizeof m.ctcss, "%u.%u", (unsigned)(found_dhz / 10u), (unsigned)(found_dhz % 10u));
#endif
	ab_copy_draw(&m);
}

static void enter(void)
{
#if CONFIG_SWEEP
	restart();
#else
	ui_toast("Pas encore sur la radio");
#endif
}

static void stop(void)
{
#if CONFIG_SWEEP
	radio_req_sweep_tone(0);
#endif
}

#if CONFIG_SWEEP
static char msg[32];

static int fq(char *d, size_t n, uint32_t hz)
{
	return snprintf(d, n, "%lu.%03lu", (unsigned long)(hz / 1000000u), (unsigned long)(hz / 1000u % 1000u));
}

// OK on step 3: A (the VFO, in FM) on the frequency, its tone both ways
static void to_a(void)
{
	radio_req_vfo(true);
	radio_req_vfo_set(found_hz);
	ui_svc_mode(RADIO_MODE_FM);
	subtone_t t = { found_dhz != 0 ? TONE_CTCSS : TONE_NONE, found_dhz };
	radio_req_tone(RADIO_TONE_BOTH, t);
	ui_go_home();
	int k = snprintf(msg, sizeof msg, "A sur ");
	k += fq(msg + k, sizeof msg - (size_t)k, found_hz);
	if (found_dhz != 0)
		snprintf(msg + k, sizeof msg - (size_t)k, " · %u.%u", (unsigned)(found_dhz / 10u), (unsigned)(found_dhz % 10u));
	ui_toast(msg);
}

static void note(void)
{
	bool ok = ab_note_add(found_hz, found_dhz, "");
	ui_go_home();
	if (ok) {
		snprintf(msg, sizeof msg, "Noté · n° %u", (unsigned)ab_note_count());
		ui_toast(msg);
	} else {
		ui_toast("Pas de place pour la note");
	}
}
#endif

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS;
	switch (ev->action) {
	case ACT_NAV_RIGHT:
		if (press) {
			stop();
			ui_push(SCR_AB_APPS, 0);
		}
		return true;
	case ACT_BACK:
		if (press)
			stop();
		return false;
	case ACT_PTT:
		return false;
#if CONFIG_SWEEP
	case ACT_SELECT:
		if (press && step == 3)
			to_a();
		return true;
	case ACT_NAV_LEFT:	// P1
		if (press && step == 3)
			note();
		return true;
	case ACT_NAV_UP:
	case ACT_NAV_DOWN:
		if (press && step == 3)
			restart();
		return true;
	default:
		return true;
#else
	default:
		if (press && ev->action != ACT_ENC_STEP)
			ui_toast("Pas encore sur la radio");
		return true;
#endif
	}
}

const ui_scr_def_t ab_copy_screen = {
	.name = "ab-copy", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
