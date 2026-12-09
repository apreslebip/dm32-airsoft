// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Info on the radio: a title and a text another page opens it with (ab_info_open); Back returns, P2 opens the apps
#include <stdio.h>
#include "ab_set.h"
#include "ui_nav.h"

static ab_info_t info;

void ab_info_open(const char *title, const char *text)
{
	snprintf(info.title, sizeof info.title, "%s", title);
	snprintf(info.text, sizeof info.text, "%s", text);
	ui_push(SCR_AB_INFO, 0);
}

static void draw(void)
{
	ab_info_draw(&info);
}

static bool key(const input_event_t *ev)
{
	if (ev->action == ACT_NAV_RIGHT) {
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_APPS, 0);
		return true;
	}
	return false;
}

const ui_scr_def_t ab_info_screen = {
	.name = "ab-info", .flags = SF_FIELD, .key = key, .draw = draw,
};
