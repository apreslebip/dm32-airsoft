// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Squelch général on the radio: the default squelch (Settings > Talk > Default squelch), 0 .. 9; Up / Down or the knob
// change it, OK saves it and returns, Back returns without saving
#include <stdio.h>
#include "ab_set.h"
#include "ui_nav.h"
#include "ui_svc.h"

static uint8_t level;

static void draw(void)
{
	ab_squelch_t m = { level };
	ab_squelch_draw(&m);
}

static void enter(void)
{
	int32_t v = ui_svc_setting_get(UI_SET_SQUELCH);
	level = (uint8_t)(v < 0 ? 0 : v > 9 ? 9 : v);
}

static void step(int d)
{
	int v = level + d;
	level = (uint8_t)(v < 0 ? 0 : v > 9 ? 9 : v);
}

static bool key(const input_event_t *ev)
{
	static char toast[32];
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_UP:
	case ACT_NAV_DOWN:
		if (press)
			step(ev->action == ACT_NAV_UP ? 1 : -1);
		return true;
	case ACT_ENC_STEP:
		step(ev->value > 0 ? 1 : -1);
		return true;
	case ACT_SELECT:
		if (ev->gesture != GESTURE_PRESS)
			return true;
		// as Settings stores it: the store, then what the UI and the radio do with it
		if (ui_svc_setting_set(UI_SET_SQUELCH, level)) {
			ui_apply_setting(UI_SET_SQUELCH, level);
			ui_svc_apply(UI_SET_SQUELCH, level);
			ui_pop();
			snprintf(toast, sizeof toast, "Squelch général : %u", (unsigned)level);
			ui_toast(toast);
		} else {
			ui_toast("Pas de sauvegarde : réessayer");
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

const ui_scr_def_t ab_squelch_screen = {
	.name = "ab-squelch", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
