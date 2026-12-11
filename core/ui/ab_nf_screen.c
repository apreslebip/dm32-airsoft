// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Nouvelle fréq. on the radio: a digit on Home opens it with that digit (ui_push(SCR_AB_NF, '0' + digit); 0 opens
// it empty). 1: six digits make the frequency, refused outside the radio's bands. 2: listen on A (the VFO set to it)
// or save it. 3: its name, the digit keys tapping letters as on a phone. 6: FM or DMR (P1 or P2 at once). FM, 4: its
// CTCSS (885 is 88.5, 0 none). DMR, 7: its color code (0 to 15, the knob, the arrows or digits), 8: its timeslot (P1
// or P2 at once). 5: the lists (the codeplug's zones) to put it in, then a new channel written and added to each with
// the zone editor's storage job. A DMR channel saved here has no talkgroup of its own (out of the mission: Home shows
// its color code and timeslot). Listening on B isn't on the radio yet. * erases, Back goes a step back
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ab_nf.h"
#include "board.h"
#include "codeplug/codeplug.h"
#if CONFIG_ZONE_EDIT
#include "codeplug/zone_edit.h"
#endif
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define NAME_MAX	12
#define TAP_MS		900u	// the same key again within this: the next letter on it

static ab_nf_t m;
static char ctd[5];		// the CTCSS digits typed
static char ccd[3];		// the color code digits typed
static uint16_t row, first;	// step 5: the row selected (a zone, or the save row after them) and the first shown
static uint64_t on;		// step 5: the zones ticked (the first 64)
static uint8_t tap_key, tap_i;
static uint32_t tap_ms;

static uint32_t hz(void)
{
	return (uint32_t)strtoul(m.d, NULL, 10) * 1000u;
}

static uint16_t zones(void)
{
	uint16_t n = codeplug_zone_count();
	return n > 64u ? 64u : n;
}

static void draw(void)
{
	if (m.step == 5) {
		uint16_t zc = zones();
		m.nl = (uint8_t)(zc < AB_NF_LISTS ? zc : AB_NF_LISTS);
		if (row < zc && row < first)
			first = row;
		if (row < zc && row >= first + m.nl)
			first = (uint16_t)(row - m.nl + 1u);
		for (uint8_t i = 0; i < m.nl; i++) {
			if (!codeplug_zone_name((uint16_t)(first + i), m.list[i]))
				m.list[i][0] = 0;
			m.on[i] = (on >> (first + i)) & 1u;
		}
		m.sel = row >= zc ? m.nl : (uint8_t)(row - first);
	}
	ab_nf_draw(&m);
}

static uint32_t preset_hz;		// ab_nf_preset: a note to save, opened at its name
static uint16_t preset_ct;

void ab_nf_preset(uint32_t hz, uint16_t ctcss_dhz)
{
	preset_hz = hz;
	preset_ct = ctcss_dhz;
}

static void ct_digit(char c);

static void enter(void)
{
	uint16_t arg = ui_frame()->arg;
	memset(&m, 0, sizeof m);
	m.step = 1;
	m.card = 'A';
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on && ui_st.dual.sel)
		m.card = 'B';
#endif
	if (arg >= '0' && arg <= '9')
		m.d[0] = (char)arg;
	ctd[0] = 0;
	ccd[0] = 0;
	m.cc = 1;			// the simulator's defaults (cc ?? 1, it || 1)
	m.ts = 1;
	on = 1u;	// the first list ticked, as the simulator opens it (ls [1,0,0])
	row = first = 0;
	tap_key = 0;
	if ((arg == AB_NF_FROM_NOTE || arg == AB_NF_FROM_A) && preset_hz != 0) {
		// a note: its frequency (to the kHz, as typed) and CTCSS, the name next
		snprintf(m.d, sizeof m.d, "%06lu", (unsigned long)(preset_hz / 1000u % 1000000u));
		char t[6];
		snprintf(t, sizeof t, "%u", (unsigned)preset_ct);
		for (const char *p = preset_ct ? t : ""; *p; p++)
			ct_digit(*p);
		m.step = 3;
		on = arg == AB_NF_FROM_NOTE && zones() > 1u ? 2u : 1u;	// Notes > Ranger ticks the second list (simulator); P2 held the first
		preset_hz = 0;
	}
}

static void fmt(char *d, size_t n)
{
	snprintf(d, n, "%.3s.%.3s", m.d, m.d + 3);
}

static void listen(void)
{
	static char msg[24];
	char card = 'A';
#if CONFIG_DUAL_WATCH
	if (m.card == 'B') {
		if (!ui_dual_vfo_set(hz()))
			return;
		card = 'B';
	}
#endif
	if (card == 'A') {
		radio_req_vfo(true);
		radio_req_vfo_set(hz());
	}
	ui_go_home();
	char f[12];
	fmt(f, sizeof f);
	snprintf(msg, sizeof msg, "%c sur %s", card, f);
	ui_toast(msg);
}

static void save(void)
{
	static char msg[40];
	if (on == 0) {
		ui_toast("Cocher une liste");
		return;
	}
#if CONFIG_ZONE_EDIT
	static zone_op_t op;
	uint16_t num = codeplug_free_channel();
	if (num == 0) {
		ui_toast("Mémoire pleine");
		return;
	}
	memset(&op, 0, sizeof op);
	channel_t *c = &op.ch;
	if (m.name[0])
		snprintf(c->name, sizeof c->name, "%s", m.name);
	else
		fmt(c->name, sizeof c->name);
	c->rx_hz = c->tx_hz = hz();
	c->mode = m.dmr ? RADIO_MODE_DMR : RADIO_MODE_FM;
	c->bw = RADIO_BW_12K5;
	c->power = CODEPLUG_POWER_DEFAULT;
	c->timeslot = 1;
	c->rx_only = !board_in_band(c->rx_hz, true);
	if (m.dmr) {
		// no contact: out of the mission (ab_off_mission); PTT goes to the radio's default talkgroup
		c->color_code = m.cc;
		c->timeslot = m.ts;
	} else if (m.ct[0]) {
		uint32_t v = (uint32_t)strtoul(ctd, NULL, 10);
		c->rx_tone.type = c->tx_tone.type = TONE_CTCSS;
		c->rx_tone.value = c->tx_tone.value = (uint16_t)(strlen(ctd) >= 3 ? v : v * 10u);
	}
	// the channel goes into the first zone ticked as a new one, then into the others
	bool added = false;
	for (uint16_t z = 0; z < zones(); z++) {
		if (!((on >> z) & 1u))
			continue;
		static zone_t zz;	// large (80 channels): not on the task's stack
		uint16_t pos = codeplug_zone(z, &zz) ? zz.count : 0u;
		op.kind = added ? ZONE_OP_INSERT : ZONE_OP_ADD_NEW;
		op.zone = z;
		op.pos = pos;
		op.channel = num;
		if (!ui_svc_zone_edit(&op)) {
			ui_toast("Ecriture en cours : réessayer");
			return;
		}
		added = true;
	}
	ui_go_home();
	snprintf(msg, sizeof msg, "%s enregistré", c->name);
	ui_toast(msg);
#else
	(void)msg;
	ui_toast("Enregistrement absent de cette version");
#endif
}

// The phone keypad's letters (the simulator's LET)
static void tap(uint8_t k)
{
	static const char *const let[10] = { " ", "1", "ABC", "DEF", "GHI", "JKL", "MNO", "PQRS", "TUV", "WXYZ" };
	size_t n = strlen(m.name);
	const char *l = let[k];
	if (n >= NAME_MAX)	// at the limit nothing moves, not even the last letter's cycle (the simulator)
		return;
	if (k == tap_key && ui_st.now_ms - tap_ms < TAP_MS && n > 0) {
		tap_i++;
		n--;
	} else {
		tap_key = k;
		tap_i = 0;
	}
	tap_ms = ui_st.now_ms;
	m.name[n] = l[tap_i % strlen(l)];
	m.name[n + 1] = 0;
}

static void ct_digit(char c)
{
	size_t n = strlen(ctd);
	if (n >= 4)
		return;
	ctd[n] = c;
	ctd[n + 1] = 0;
	if (strcmp(ctd, "0") == 0) {
		ctd[0] = 0;
		m.ct[0] = 0;
		return;
	}
	n++;
	if (n >= 3)
		snprintf(m.ct, sizeof m.ct, "%.*s.%c", (int)(n - 1), ctd, ctd[n - 1]);
	else
		snprintf(m.ct, sizeof m.ct, "%s", ctd);
}

// Step 6 picked: DMR goes to the color code, FM to the CTCSS
static void set_mode(bool dmr)
{
	m.dmr = dmr;
	m.step = dmr ? 7 : 4;
	m.sel = 0;
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS;
	bool nav = press || ev->gesture == GESTURE_REPEAT;
	bool dig = ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9;
	char c = dig ? (char)('0' + (ev->action - ACT_DIGIT_0)) : 0;
	bool knob = ev->action == ACT_ENC_STEP;
	if (knob && m.step != 6 && m.step != 7 && m.step != 8)
		return true;
	switch (m.step) {
	case 1:
		if (dig && press && strlen(m.d) < 6) {
			size_t n = strlen(m.d);
			m.d[n] = c;
			m.d[n + 1] = 0;
			if (n + 1 == 6) {
				if (board_in_band(hz(), false)) {
					m.step = 2;
					m.sel = 1;
				} else {
					m.d[0] = 0;
					ui_toast("Hors bande");
				}
			}
		} else if (ev->action == ACT_QUICK && press && m.d[0]) {
			m.d[strlen(m.d) - 1] = 0;
		} else if (ev->action == ACT_BACK) {
			return false;
		}
		return true;
	case 2:
		if ((ev->action == ACT_NAV_UP || ev->action == ACT_NAV_DOWN) && nav)
			m.sel = (uint8_t)(1u - m.sel);
		else if (ev->action == ACT_NAV_LEFT && press)
			listen();
		else if (ev->action == ACT_NAV_RIGHT && press)
			m.step = 3;
		else if (ev->action == ACT_SELECT && press) {
			if (m.sel == 0)
				listen();
			else
				m.step = 3;
		} else if (ev->action == ACT_BACK && press) {
			m.step = 1;
			m.d[0] = 0;
		} else if (ev->action == ACT_BACK) {
			return false;
		}
		return true;
	case 3:
		if (dig && press)
			tap((uint8_t)(c - '0'));
		else if (ev->action == ACT_QUICK && press && m.name[0]) {
			m.name[strlen(m.name) - 1] = 0;
			tap_key = 0;
		} else if (ev->action == ACT_SELECT && press) {
			m.step = 6;
			m.sel = m.dmr ? 1 : 0;
		} else if (ev->action == ACT_BACK && press)
			m.step = 2;
		else if (ev->action == ACT_BACK)
			return false;
		return true;
	case 4:
		if (dig && press)
			ct_digit(c);
		else if (ev->action == ACT_QUICK && press) {
			ctd[0] = 0;
			m.ct[0] = 0;
		} else if (ev->action == ACT_SELECT && press) {
			m.step = 5;
			row = first = 0;
		} else if (ev->action == ACT_BACK && press) {
			m.step = 6;
			m.sel = 0;
		} else if (ev->action == ACT_BACK)
			return false;
		return true;
	case 6:
		// FM or DMR: P1 or P2 at once, or the arrows (or the knob) then OK
		if (knob || ((ev->action == ACT_NAV_UP || ev->action == ACT_NAV_DOWN) && nav))
			m.sel = (uint8_t)(1u - m.sel);
		else if ((ev->action == ACT_NAV_LEFT || ev->action == ACT_NAV_RIGHT || ev->action == ACT_SELECT) && press)
			set_mode(ev->action == ACT_SELECT ? m.sel == 1 : ev->action == ACT_NAV_RIGHT);
		else if (ev->action == ACT_BACK && press)
			m.step = 3;
		else if (ev->action == ACT_BACK)
			return false;
		return true;
	case 7:
		// the color code: the knob or the arrows step it (up and clockwise: +1), digits type it (past 15 a digit
		// starts again), * makes it 0
		if (knob || ((ev->action == ACT_NAV_UP || ev->action == ACT_NAV_DOWN) && nav)) {
			bool up = knob ? ev->value > 0 : ev->action == ACT_NAV_UP;
			m.cc = (uint8_t)((m.cc + (up ? 1u : 15u)) % 16u);
			ccd[0] = 0;
		} else if (dig && press) {
			size_t n = strlen(ccd);
			if (n >= 2)
				n = 0;
			ccd[n] = c;
			ccd[n + 1] = 0;
			if (atoi(ccd) > 15) {
				ccd[0] = c;
				ccd[1] = 0;
			}
			m.cc = (uint8_t)atoi(ccd);
		} else if (ev->action == ACT_QUICK && press) {
			ccd[0] = 0;
			m.cc = 0;
		} else if (ev->action == ACT_SELECT && press) {
			m.step = 8;
			m.sel = (uint8_t)(m.ts - 1u);
		} else if (ev->action == ACT_BACK && press) {
			m.step = 6;
			m.sel = 1;
		} else if (ev->action == ACT_BACK)
			return false;
		return true;
	case 8:
		// the timeslot: P1 or P2 at once, or the arrows (or the knob) then OK
		if (knob || ((ev->action == ACT_NAV_UP || ev->action == ACT_NAV_DOWN) && nav))
			m.sel = (uint8_t)(1u - m.sel);
		else if ((ev->action == ACT_NAV_LEFT || ev->action == ACT_NAV_RIGHT || ev->action == ACT_SELECT) && press) {
			m.ts = ev->action == ACT_SELECT ? (uint8_t)(m.sel + 1u) : ev->action == ACT_NAV_RIGHT ? 2u : 1u;
			m.step = 5;
			row = first = 0;
		} else if (ev->action == ACT_BACK && press)
			m.step = 7;
		else if (ev->action == ACT_BACK)
			return false;
		return true;
	default: {
		uint16_t n = (uint16_t)(zones() + 1u);
		if ((ev->action == ACT_NAV_UP || ev->action == ACT_NAV_DOWN) && nav)
			row = (uint16_t)((row + (ev->action == ACT_NAV_DOWN ? 1u : n - 1u)) % n);
		else if (ev->action == ACT_SELECT && press) {
			if (row < zones())
				on ^= (uint64_t)1u << row;
			else
				save();
		} else if (ev->action == ACT_BACK && press)
			m.step = m.dmr ? 8 : 4;
		else if (ev->action == ACT_BACK)
			return false;
		return true;
	}
	}
}

const ui_scr_def_t ab_nf_screen = {
	.name = "ab-nf", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
