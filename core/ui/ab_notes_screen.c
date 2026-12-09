// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Notes on the radio: the radio keeps no notes yet, so the list is empty ("Aucune note"); P1 (Ranger) and * (Effacer)
// say so, Back returns to Listes, P2 opens the apps
#include <string.h>
#include "ab_pickers.h"
#include "ui_nav.h"
#include "ui_screens.h"

static void draw(void)
{
	static ab_pk_rows_t m;
	memset(&m, 0, sizeof m);
	ab_notes_draw(&m);
}

static bool key(const input_event_t *ev)
{
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
	case ACT_ENC_STEP:
	case ACT_SELECT:
		return true;
	case ACT_NAV_LEFT:
	case ACT_QUICK:
		if (ev->gesture == GESTURE_PRESS)
			ui_toast("Pas de note");
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_APPS, 0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_notes_screen = {
	.name = "ab-notes", .flags = SF_FIELD, .key = key, .draw = draw,
};
