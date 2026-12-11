// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Notes on the radio: the frequencies noted (ab_store.h), newest first, four rows at a time as the simulator shows
// them: the frequency with its last digits small, its CTCSS, its name or how long ago it was noted. Up / Down and the
// knob move, OK listens on A (the VFO on that frequency and CTCSS, in FM), * erases the note, P1 (Ranger: save it as
// a channel) isn't on the radio yet, Back returns to Listes, P2 opens the apps
#include <stdio.h>
#include <string.h>
#include "ab_pickers.h"
#include "ab_store.h"
#include "ab_nf.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define SHOWN	4	// rows at once (the simulator's WIN(S.notes, 4))

static uint8_t sel;

static void age(const ab_note_t *n, char *s, size_t len)
{
	if (n->name[0]) {
		snprintf(s, len, "%s", n->name);
		return;
	}
	if (n->when_s == AB_NOTE_EARLIER) {
		snprintf(s, len, "avant");	// noted before this power-on: the radio has no clock
		return;
	}
	uint32_t now = ab_store_now_s(), m = now > n->when_s ? (now - n->when_s) / 60u : 0;
	if (m < 60)
		snprintf(s, len, "%lu min", (unsigned long)m);
	else
		snprintf(s, len, "%lu h", (unsigned long)(m / 60u));
}

static void draw(void)
{
	static ab_pk_rows_t m;
	ab_store_poll();
	memset(&m, 0, sizeof m);
	uint8_t total = ab_note_count();
	if (sel >= total)
		sel = 0;
	m.total = total;
	int o = (int)sel - SHOWN + 1;
	if (o > (int)total - SHOWN)
		o = (int)total - SHOWN;
	if (o < 0)
		o = 0;
	for (uint8_t i = (uint8_t)o; i < total && m.n < SHOWN; i++) {
		ab_note_t n;
		if (!ab_note_get(i, &n))
			break;
		ab_pk_row_t *r = &m.r[m.n];
		snprintf(r->name, sizeof r->name, "%lu.%03lu", (unsigned long)(n.hz / 1000000u),
			 (unsigned long)(n.hz / 1000u % 1000u));
		snprintf(r->name_sub, sizeof r->name_sub, "%02lu", (unsigned long)(n.hz / 10u % 100u));
		age(&n, r->right, sizeof r->right);
		if (n.ctcss_dhz)
			snprintf(r->sub, sizeof r->sub, "CT %u.%u", n.ctcss_dhz / 10u, n.ctcss_dhz % 10u);
		else
			snprintf(r->sub, sizeof r->sub, "pas de CTCSS");
		if (i == sel)
			m.sel = m.n;
		m.n++;
	}
	ab_notes_draw(&m);
}

static void enter(void)
{
	sel = 0;
}

// OK on the note: the selected card's VFO (A, or B in dual watch) on its frequency, in FM, with its CTCSS both ways
// (none clears the VFO's)
static void listen(void)
{
	static char msg[32];
	ab_note_t n;
	if (!ab_note_get(sel, &n))
		return;
	char card = 'A';
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on && ui_st.dual.sel) {
		if (!ui_dual_vfo_set(n.hz))
			return;
		card = 'B';
	}
#endif
	if (card == 'A') {
		radio_req_vfo(true);
		radio_req_vfo_set(n.hz);
	}
#if CONFIG_FM
	ui_svc_mode(RADIO_MODE_FM);
#endif
	subtone_t t = { .type = n.ctcss_dhz ? TONE_CTCSS : TONE_NONE, .value = n.ctcss_dhz };
	radio_req_tone(RADIO_TONE_BOTH, t);
	ui_go_home();
	int k = snprintf(msg, sizeof msg, "%c sur %lu.%03lu", card, (unsigned long)(n.hz / 1000000u),
			 (unsigned long)(n.hz / 1000u % 1000u));
	if (n.ctcss_dhz && k > 0 && (size_t)k < sizeof msg)
		snprintf(msg + k, sizeof msg - (size_t)k, " · %u.%u", n.ctcss_dhz / 10u, n.ctcss_dhz % 10u);
	ui_toast(msg);
}

static bool key(const input_event_t *ev)
{
	uint8_t total = ab_note_count();
	bool press = ev->gesture == GESTURE_PRESS;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
	case ACT_ENC_STEP: {
		if (total == 0 || (ev->action != ACT_ENC_STEP && !press && ev->gesture != GESTURE_REPEAT))
			return true;
		bool down = ev->action == ACT_NAV_DOWN || (ev->action == ACT_ENC_STEP && ev->value > 0);
		sel = (uint8_t)(down ? (sel + 1u) % total : (sel + total - 1u) % total);
		return true;
	}
	case ACT_SELECT:
		if (press && total)
			listen();
		return true;
	case ACT_QUICK:
		if (press && total) {
			ab_note_delete(sel);
			sel = 0;
			ui_toast("Note effacée");
		}
		return true;
	case ACT_NAV_LEFT:		// P1 Ranger: save the note as a channel (the new frequency wizard, at its name)
		if (press && total) {
			ab_note_t n;
			if (ab_note_get(sel, &n)) {
				ab_nf_preset(n.hz, n.ctcss_dhz);
				ui_push(SCR_AB_NF, AB_NF_FROM_NOTE);
			}
		}
		return true;
	case ACT_NAV_RIGHT:
		if (press)
			ui_go_apps(3);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_notes_screen = {
	.name = "ab-notes", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
