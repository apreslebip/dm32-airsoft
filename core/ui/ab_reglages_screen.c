// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Réglages on the radio: the general settings, each row's value read from the radio (the squelch, the language);
// Up / Down or the knob move, OK opens the row's page, P2 opens the apps, Back returns
#include <stdio.h>
#include <string.h>
#include "ab_set.h"
#include "codeplug/codeplug.h"
#include "i18n.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

static uint8_t sel;

static void draw(void)
{
	static ab_reglages_t m;
	memset(&m, 0, sizeof m);
	m.sel = sel;
	snprintf(m.value[0], sizeof m.value[0], "%ld", (long)ui_svc_setting_get(UI_SET_SQUELCH));
	snprintf(m.value[1], sizeof m.value[1], "Off");		// discreet mode isn't on the radio yet: always off
	for (int i = 2; i <= 5; i++)
		snprintf(m.value[i], sizeof m.value[i], "›");
	snprintf(m.value[6], sizeof m.value[6], "%s", lang_name(lang_current()));
	ab_reglages_draw(&m);
}

static void enter(void)
{
	uint16_t a = ui_frame()->arg;
	sel = a < AB_REGLAGES_ROWS ? (uint8_t)a : 0;
}

// Identité: the radio's name and DMR ID from the codeplug
static void identity(void)
{
	static char text[AB_INFO_MAX];
	char name[CODEPLUG_NAME_LEN + 1];
	codeplug_radio_name(name);
#if CONFIG_DMR
	uint32_t id = codeplug_dmr_id();
#else
	uint32_t id = 0;	// an FM-only build stores no DMR ID
#endif
	if (id == 0)
		snprintf(text, sizeof text, "%s%sPas d'ID DMR", name, name[0] ? " · " : "");
	else
		snprintf(text, sizeof text, "%s%sID %lu", name, name[0] ? " · " : "", (unsigned long)id);
	ab_info_open("IDENTITE", text);
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			sel = (uint8_t)((sel + (ev->action == ACT_NAV_DOWN ? 1u : AB_REGLAGES_ROWS - 1u)) % AB_REGLAGES_ROWS);
		return true;
	case ACT_ENC_STEP:
		sel = (uint8_t)((sel + (ev->value > 0 ? 1u : AB_REGLAGES_ROWS - 1u)) % AB_REGLAGES_ROWS);
		return true;
	case ACT_SELECT:
		if (ev->gesture != GESTURE_PRESS)
			return true;
		switch (sel) {
		case 0: ui_push(SCR_AB_SQUELCH, 0); break;
		case 1: ui_push(SCR_AB_DISCRETC, 0); break;
		case 2: ui_push(SCR_AB_AFFICHAGE, 0); break;
		case 3: ui_push(SCR_AB_ENERGIE, 0); break;
		case 4: ui_push(SCR_AB_TOUCHES, 0); break;
		case 5: identity(); break;
		default: ui_push(SCR_AB_LANGUE, 0); break;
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

const ui_scr_def_t ab_reglages_screen = {
	.name = "ab-reglages", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
