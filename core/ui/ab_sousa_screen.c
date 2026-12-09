// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Quoi sous A ? on the radio: Canal picks B's channel (the dual watch starts there), Scan picks what the scan sweeps,
// Rien stops the dual watch and the scan and returns Home. Up / Down or the knob move, OK opens, Back returns
#include "ab_pickers.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

static uint8_t sel;

static void draw(void)
{
	ab_sousa_draw(sel);
}

static void enter(void)
{
	sel = 0;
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
			ui_push(SCR_AB_BPICK, 0);
#else
			ui_toast("Pas encore sur la radio");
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
			ui_push(SCR_AB_APPS, 0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_sousa_screen = {
	.name = "ab-sousa", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
