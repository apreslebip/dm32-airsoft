// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Quoi sous A ? on the radio: Canal picks B's channel (the dual watch starts there), Scan picks what the scan sweeps,
// Rien stops the dual watch and the scan and returns Home. Up / Down or the knob move, OK opens, Back returns. It opens
// on what is under A now. Canal with B off and a B set before (B was on the last time Sous A opened) sets that B again
// at once, "B · <name>"; the first time, or with B on, the list of channels
#include <stdio.h>
#include "ab_pickers.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

static uint8_t sel;
#if CONFIG_DUAL_WATCH
static bool b_set;			// a B to set again
static ui_dual_ref_t b_ref;
static char b_name[CODEPLUG_NAME_LEN + 1];
#endif

static void draw(void)
{
	ab_sousa_draw(sel);
}

static void enter(void)
{
	sel = 2;
#if CONFIG_DUAL_WATCH
	ui_dual_ref_t r[2];
	uint8_t on;
	if (ui_st.dual.on && ui_svc_dual_get(r, &on)) {
		b_ref = r[1];
		snprintf(b_name, sizeof b_name, "%s", ui_st.dual.pane[1].name);
		b_set = true;
	}
	if (ui_st.dual.on)
		sel = 0;
	else
#endif
	if (ui_st.scanning)
		sel = 1;
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			sel = (uint8_t)((sel + (ev->action == ACT_NAV_DOWN ? 1u : 2u)) % 3u);
		return true;
	case ACT_ENC_STEP:
		sel = (uint8_t)((sel + (ev->value > 0 ? 1u : 2u)) % 3u);
		return true;
	case ACT_SELECT:
		if (ev->gesture != GESTURE_PRESS)
			return true;
		if (sel == 0) {
#if CONFIG_DUAL_WATCH
			if (b_set && !ui_st.dual.on) {
				static char msg[CODEPLUG_NAME_LEN + 8];
				if (ui_st.scanning) {
					(void)ui_svc_scan(false);
					ui_st.scanning = false;
				}
				ui_go_home();
				if (ui_dual_start(&b_ref)) {
					snprintf(msg, sizeof msg, "B · %s", b_name);
					ui_toast(msg);
				}
				return true;
			}
			ui_push(SCR_AB_BPICK, 0);
#else
			ui_toast("Double veille absente de cette version");
#endif
		} else if (sel == 1) {
			ui_push(SCR_AB_SCANLIST, 0);
		} else {
#if CONFIG_DUAL_WATCH
			if (ui_st.dual.on)
				ui_dual_stop();
#endif
			if (ui_st.scanning) {
				(void)ui_svc_scan(false);
				ui_st.scanning = false;
			}
			ui_go_home();
			ui_toast("A seul");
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

const ui_scr_def_t ab_sousa_screen = {
	.name = "ab-sousa", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
