// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// Receiver sweeps (CONFIG_SWEEP): the engine (core/radio/sweep.c) on its own, then the Scope and Copy screens
// (core/ui/ab_scope_screen.c, ab_copy_screen.c) on the UI simulator with a scripted radio core behind
// radio_req_sweep / radio_req_sweep_tone / radio_get_sweep.
#include <stdio.h>
#include <string.h>
#include "sim/ui_sim.h"
#include "ui/ui_app.h"
#include "ui/ab_store.h"
#include "radio/sweep.h"
#include "radio/tones.h"
#include "config.h"

static int fails;

#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)

// --- The engine ---

static void engine(void)
{
	sweep_t s;
	memset(&s, 0, sizeof s);
	uint32_t t = 1000;
	CHECK(!sweep_level(&s, 446000000u, 12500u, 0, t), "an empty window starts nothing");
	CHECK(sweep_level(&s, 446000000u, 12500u, 4, t), "a window starts");
	CHECK(sweep_hz(&s) == 446000000u && s.dbm[0] == RADIO_SWEEP_NONE, "first step, nothing read");
	CHECK(sweep_poll(&s, t + 25, -90, false, false) == SWEEP_STAY, "the settle reads nothing");
	CHECK(sweep_poll(&s, t + 50, -90, false, false) == SWEEP_RETUNE, "past the settle: read, next step");
	CHECK(s.dbm[0] == -90 && sweep_hz(&s) == 446012500u, "step 0 kept, on step 1");
	t += 50;
	for (int i = 1; i < 4; i++) {
		t += 50;
		CHECK(sweep_poll(&s, t, (int16_t)(-100 - i), false, false) == SWEEP_RETUNE, "step %d", i);
	}
	CHECK(s.passes == 1 && s.at == 0 && s.dbm[3] == -103, "a pass over the window");
	CHECK(sweep_level(&s, 446000000u, 12500u, 4, t) && s.passes == 1, "the same window renews, readings kept");
	CHECK(sweep_poll(&s, t + SWEEP_KEEP_MS, -90, false, false) == SWEEP_END, "not renewed: ends");
	CHECK(sweep_clamp(-200) == -127 && sweep_clamp(10) == 10, "clamp");

	// A tone search: no carrier, nothing moves; a carrier without the tone moves on; the tone with it is found
	memset(&s, 0, sizeof s);
	t = 5000;
	CHECK(sweep_tone(&s, 446093750u, t), "a tone search starts");
	CHECK(sweep_tone_dhz(&s) == tones_ctcss[0], "the first tone");
	for (int i = 1; i <= 40; i++)
		CHECK(sweep_poll(&s, t + 25u * (uint32_t)i, -60, false, false) == SWEEP_STAY, "no carrier");
	t += 1000;
	CHECK(s.at == 0, "still the first tone");
	s.kept_ms = t;		// renewed, as the screen does at every redraw
	int retunes = 0;
	for (int i = 1; i <= 20; i++)
		retunes += sweep_poll(&s, t + 25u * (uint32_t)i, -60, true, false) == SWEEP_RETUNE;
	CHECK(retunes == 1 && s.at == 1, "a carrier without the tone: the next one (%d, %u)", retunes, s.at);
	t += 500;
	s.kept_ms = t;
	while (sweep_tone_dhz(&s) != 885 && s.at < TONES_CTCSS_COUNT - 1) {
		t += 25;
		s.kept_ms = t;
		sweep_poll(&s, t, -60, true, false);
	}
	CHECK(sweep_tone_dhz(&s) == 885, "on 88.5 (%u)", sweep_tone_dhz(&s));
	t += 60;
	CHECK(sweep_poll(&s, t, -60, true, true) == SWEEP_STAY, "one match isn't enough");
	CHECK(sweep_poll(&s, t + 25, -60, true, true) == SWEEP_END && s.done && s.found_dhz == 885, "found");
	sweep_end(&s);
	CHECK(!sweep_tone(&s, 446093750u, t + 50) && s.done, "asked again there: still found, nothing restarts");

	// A carrier with none of the tones
	memset(&s, 0, sizeof s);
	t = 20000;
	sweep_tone(&s, 446000000u, t);
	sweep_act_t a = SWEEP_STAY;
	for (int i = 1; i < 2000 && a != SWEEP_END; i++) {
		t += 25;
		s.kept_ms = t;
		a = sweep_poll(&s, t, -60, true, false);
	}
	CHECK(a == SWEEP_END && s.done && s.found_dhz == 0, "none of the tones");
}

// --- The screens, with a scripted radio core ---

static radio_sweep_view_t fake;
static uint32_t asked_start, asked_tone;
static uint8_t asked_count;

void radio_req_sweep(uint32_t start_hz, uint32_t step_hz, uint8_t count)
{
	asked_start = start_hz;
	asked_count = count;
	if (count == 0) {
		fake.state = RSWEEP_OFF;
		return;
	}
	if (fake.state != RSWEEP_LEVEL || fake.start_hz != start_hz || fake.count != count) {
		fake.state = RSWEEP_LEVEL;
		fake.start_hz = start_hz;
		fake.step_hz = step_hz;
		fake.count = count;
		fake.passes = 0;
		memset(fake.dbm, RADIO_SWEEP_NONE, sizeof fake.dbm);
	}
}

void radio_req_sweep_tone(uint32_t hz)
{
	asked_tone = hz;
	if (hz == 0) {
		fake.state = RSWEEP_OFF;
		fake.tone_done = false;
		return;
	}
	if (!fake.tone_done) {
		fake.state = RSWEEP_TONE;
		fake.tone_hz = hz;
	}
}

void radio_req_bcast_seek(bool up) { (void)up; }
void radio_get_sweep(radio_sweep_view_t *out) { *out = fake; }

static bool run(const char *script)
{
	char buf[200], err[300];
	snprintf(buf, sizeof buf, "%s", script);
	if (!sim_run(buf, err, sizeof err)) {
		printf("FAIL '%s': %s\n", script, err);
		fails++;
		return false;
	}
	return true;
}

static void screens(void)
{
	ui_app_status_t st;
	// Scope: the window asked for, the bars from it, P1 notes the cursor, Back stops the sweep
	memset(&fake, 0, sizeof fake);
	sim_reset(sim_geom_find("240x320i10x5"), SIM_MAP_M);
	run("right 3 wait:1100");
	ui_app_status(&st);
	CHECK(strcmp(st.screen, "ab-scope") == 0, "scope open (%s)", st.screen);
	CHECK(asked_start == 445956250u && asked_count == 24, "the PMR window asked for (%u %u)", asked_start, asked_count);
	for (int i = 0; i < 24; i++)
		fake.dbm[i] = (int8_t)(i == 10 ? -60 : -120);
	fake.passes = 1;
	uint8_t notes = ab_note_count();
	run("wait:1100 left");
	CHECK(ab_note_count() == (uint8_t)(notes + 1u), "P1 notes the cursor");
	ab_note_t n;
	CHECK(ab_note_get(0, &n) && n.hz == 446081250u, "the cursor's frequency noted (%u)", n.hz);
	run("back");
	CHECK(asked_count == 0, "Back stops the sweep");

	// Copy: a strong signal on PMR 8, then its tone, then A on both
	memset(&fake, 0, sizeof fake);
	sim_reset(sim_geom_find("240x320i10x5"), SIM_MAP_M);
	run("right 4 wait:1100");
	ui_app_status(&st);
	CHECK(strcmp(st.screen, "ab-copy") == 0, "copy open (%s)", st.screen);
	CHECK(fake.state == RSWEEP_LEVEL && fake.start_hz == 446006250u && fake.count == 16, "PMR searched first");
	for (int i = 0; i < 16; i++)
		fake.dbm[i] = (int8_t)(i == 7 ? -45 : -118);
	fake.passes = 1;
	run("wait:1100");
	CHECK(asked_tone == 446093750u && fake.state == RSWEEP_TONE, "the tone searched on PMR 8 (%u)", asked_tone);
	fake.tones_tried = 9;
	run("wait:1100");
	fake.tone_done = true;
	fake.tone_dhz = 885;
	fake.state = RSWEEP_OFF;
	run("wait:1100");
	CHECK(asked_tone == 0, "the search over: A given back");
	run("ok");
	ui_app_status(&st);
	const radio_view_t *v = sim_view();
	CHECK(strcmp(st.screen, "home") == 0, "OK: Home (%s)", st.screen);
	CHECK(v->vfo && v->ch.rx_hz == 446093750u, "A on the frequency (%u)", v->ch.rx_hz);
	CHECK(v->ch.rx_tone.type == TONE_CTCSS && v->ch.rx_tone.value == 885, "and its tone (%u)", v->ch.rx_tone.value);
	CHECK(strstr(st.toast, "88.5") != NULL, "the toast says so (%s)", st.toast);

	// Nothing stands out on PMR: LPD433 next
	memset(&fake, 0, sizeof fake);
	sim_reset(sim_geom_find("240x320i10x5"), SIM_MAP_M);
	run("right 4 wait:1100");
	for (int i = 0; i < 16; i++)
		fake.dbm[i] = -118;
	fake.passes = 1;
	run("wait:1100");
	CHECK(fake.start_hz == 433075000u && fake.count == 69, "LPD433 next (%u)", fake.start_hz);
}

int main(void)
{
	engine();
	screens();
	printf("abRfTest: %d failures\n", fails);
	return fails != 0;
}
