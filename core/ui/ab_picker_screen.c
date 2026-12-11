// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// A · canal and B's channel on the radio: the channels of a zone (the current one first), Up / Down move, the knob
// shows the next or previous zone. OK tunes A to the channel (and its zone) and returns Home; for B it starts the dual
// watch with that channel as B (today's radio core watches two channels of one zone, ui_dual_start says when it
// can't; once it runs, Home shows B and no toast, as the simulator). Back returns, P2 opens the apps
#include <stdio.h>
#include <string.h>
#include "ab_hooks.h"
#include "ab_pickers.h"
#include "codeplug/codeplug.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

static uint16_t zone, sel;
static zone_t z;	// static: not on the UI task's stack

static void load(void)
{
	if (!codeplug_zone(zone, &z))
		z.count = 0;
	if (sel >= z.count)
		sel = 0;
}

static void draw_list(bool b)
{
	static ab_pk_rows_t m;
	static channel_t ch;
	memset(&m, 0, sizeof m);
	load();
	m.total = z.count;
	uint16_t first = sel >= AB_PK_ROWS ? (uint16_t)(sel - AB_PK_ROWS + 1u) : 0u;
	for (uint16_t i = first; i < z.count && m.n < AB_PK_ROWS; i++) {
		ab_pk_row_t *r = &m.r[m.n];
		if (i == sel)
			m.sel = m.n;
		m.n++;
		if (!codeplug_channel(z.channels[i], &ch))
			continue;
		snprintf(r->name, sizeof r->name, "%s", ch.name);
		snprintf(r->right, sizeof r->right, "%lu.%03lu", (unsigned long)(ch.rx_hz / 1000000u),
			 (unsigned long)(ch.rx_hz / 1000u % 1000u));
		snprintf(r->right_sub, sizeof r->right_sub, "%02lu", (unsigned long)(ch.rx_hz % 1000u / 10u));
		if (!b)
			snprintf(r->tag, sizeof r->tag, "%s", ch.mode == RADIO_MODE_DMR ? "DMR" : "FM");
	}
	ab_picker_draw(&m, z.name, b ? 'B' : 'A');
}

static void draw_a(void) { draw_list(false); }
static void draw_b(void) { draw_list(true); }

static void enter_a(void)
{
	const radio_view_t *v = ui_view();
	zone = v->zone_index;
	sel = v->zone_pos;
}

#if CONFIG_DUAL_WATCH
static bool b_known;		// a B was chosen: the simulator's S.wList / S.wCh, kept
static uint16_t b_zone, b_pos;
#endif

void ab_picker_init(void)
{
#if CONFIG_DUAL_WATCH
	b_known = false;
#endif
}

// B's channel opens on the last B chosen, in its list; the first time on a channel that is not A's
static void enter_b(void)
{
	const radio_view_t *v = ui_view();
	zone = v->zone_index;
	sel = 0;
#if CONFIG_DUAL_WATCH
	ui_dual_ref_t r[2];
	uint8_t on;
	if (ui_st.dual.on && ui_svc_dual_get(r, &on) && !r[1].vfo) {
		b_known = true;
		b_zone = r[1].zone;
		b_pos = r[1].pos;
	}
	if (b_known && b_zone < codeplug_zone_count()) {
		zone = b_zone;
		sel = b_pos;
		load();
		return;
	}
#endif
	load();
	if (z.count > 1)
		sel = (uint16_t)((v->zone_pos + 1u) % z.count);	// not A's channel
}

static void pick(bool b)
{
	if (z.count == 0)
		return;
	if (!b) {
		static channel_t ch;
		bool named = codeplug_channel(z.channels[sel], &ch);
		if (zone != ui_view()->zone_index)
			radio_req_zone(zone);
		radio_req_zone_pos(sel);
		ui_go_home();
		if (named)
			ui_toast(ch.name);
		return;
	}
#if CONFIG_DUAL_WATCH
	ui_dual_ref_t r = { .vfo = false, .zone = zone, .pos = sel };
	b_known = true;
	b_zone = zone;
	b_pos = sel;
	ui_go_home();
	if (ui_dual_start(&r))
		ui_st.toast = NULL;	// the simulator says nothing when B is set (its refusals still say why)
#else
	ui_toast("Double veille absente de cette version");
#endif
}

static bool key_list(const input_event_t *ev, bool b)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		load();
		if (press && z.count)
			sel = (uint16_t)((sel + (ev->action == ACT_NAV_DOWN ? 1u : z.count - 1u)) % z.count);
		return true;
	case ACT_ENC_STEP: {
		uint16_t n = codeplug_zone_count();
		if (n) {
			zone = (uint16_t)((zone + (ev->value > 0 ? 1u : n - 1u)) % n);
			sel = 0;
		}
		return true;
	}
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS) {
			load();
			pick(b);
		}
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(0);
		return true;
	default:
		return false;
	}
}

static bool key_a(const input_event_t *ev) { return key_list(ev, false); }
static bool key_b(const input_event_t *ev) { return key_list(ev, true); }

const ui_scr_def_t ab_picker_screen = {
	.name = "ab-picker", .flags = SF_FIELD, .key = key_a, .draw = draw_a, .enter = enter_a,
};

const ui_scr_def_t ab_bpick_screen = {
	.name = "ab-bpick", .flags = SF_FIELD, .key = key_b, .draw = draw_b, .enter = enter_b,
};
