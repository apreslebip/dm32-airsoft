// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Copy on the radio: this radio has no frequency counter, so the screen stays on its first step and says so; Back
// returns, P2 opens the apps
#include <string.h>
#include "ab_copy.h"
#include "ui_nav.h"
#include "ui_screens.h"

static void draw(void)
{
	ab_copy_t m;
	memset(&m, 0, sizeof m);
	m.step = 1;
	ab_copy_draw(&m);
}

static void enter(void)
{
	ui_toast("Pas encore sur la radio");
}

static bool key(const input_event_t *ev)
{
	switch (ev->action) {
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_APPS, 0);
		return true;
	case ACT_BACK:
		return false;
	default:
		if (ev->gesture == GESTURE_PRESS && ev->action != ACT_ENC_STEP)
			ui_toast("Pas encore sur la radio");
		return ev->action != ACT_PTT;
	}
}

const ui_scr_def_t ab_copy_screen = {
	.name = "ab-copy", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
