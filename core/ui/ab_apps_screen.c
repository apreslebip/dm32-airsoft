// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The apps (P2 on Home): drawn by ab_apps.c; Up / Down move, OK or 1-8 open, Back or P2 return Home. Radio FM
// is no longer one of them (Position took its place)
#include <string.h>
#include "ab_ds.h"
#include "ui_nav.h"
#include "ui_screens.h"

static uint8_t sel;

static void draw(void)
{
	ab_apps_draw(sel);
}

static void enter(void)
{
	sel = 0;
}

static void open(uint8_t i)
{
	switch (i) {
	case 0: ui_push(SCR_AB_TEXTE, 0); break;
	case 1: ui_push(SCR_AB_EQUIPE, 0); break;
	case 2: ui_push(SCR_AB_CMD, 0); break;
	case 3: ui_push(SCR_AB_LISTES, 0); break;
	case 4: ui_push(SCR_AB_PARTAGE, 0); break;
	case 5: ui_push(SCR_AB_COPY, 0); break;
	case 6: ui_push(SCR_AB_SCOPE, 0); break;
	case 7: ui_push(SCR_AB_REGLAGES, 0); break;
	default: ui_toast("Pas encore sur la radio"); break;
	}
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	if (ev->action >= ACT_DIGIT_1 && ev->action <= ACT_DIGIT_8 && ev->gesture == GESTURE_PRESS) {
		sel = (uint8_t)(ev->action - ACT_DIGIT_1);
		open(sel);
		return true;
	}
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			sel = (uint8_t)((sel + (ev->action == ACT_NAV_DOWN ? 1u : 7u)) % 8u);
		return true;
	case ACT_ENC_STEP:
		sel = (uint8_t)((sel + (ev->value > 0 ? 1u : 7u)) % 8u);
		return true;
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS)
			open(sel);
		return true;
	case ACT_NAV_RIGHT:		// P2: the menu again, i.e. back Home (« P2 = le menu, jamais retour » — Home's menu)
		if (ev->gesture == GESTURE_PRESS)
			ui_go_home();
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_apps_screen = {
	.name = "ab-apps", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
