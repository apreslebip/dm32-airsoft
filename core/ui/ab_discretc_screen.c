// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Mode discret on the radio: Normal or Discret. The radio has no discreet mode yet (screen, beeps and LED off), so it
// stays Normal: Discret says so, Normal returns
#include "ab_hooks.h"
#include "ab_set.h"
#include "ui_nav.h"

static ab_discretc_t m;

static void draw(void)
{
	ab_discretc_draw(&m);
}

static void enter(void)
{
	m.disc = ab_discret_on();
	m.sel = m.disc ? 1 : 0;		// open on Discret when it is on
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			m.sel = (uint8_t)(1u - m.sel);
		return true;
	case ACT_ENC_STEP:
		m.sel = (uint8_t)(1u - m.sel);
		return true;
	case ACT_SELECT:
		if (ev->gesture != GESTURE_PRESS)
			return true;
		if (m.sel == 1) {
			ui_push(SCR_AB_DISCRET, 0);	// the discreet screen dims and mutes; Home brings them back
		} else {
			ui_pop();
			ui_toast("Discret : off");
		}
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(7);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_discretc_screen = {
	.name = "ab-discretc", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
