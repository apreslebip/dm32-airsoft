// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Touches on the radio: what a press of SK1 or SK2 does (Settings > Keys, core/input/keyassign.h). P1 switches between
// the two keys (the simulator takes a press of the key itself), Up / Down or the knob move, OK assigns. The functions
// the radio has no key action for say so
#include <stdio.h>
#include "ab_set.h"
#include "board.h"
#include "input/keyassign.h"
#include "ui_nav.h"
#include "ui_svc.h"

#if CONFIG_KEY_ASSIGN
// ab_touches_fns as KEYFN_*, -1 none yet: Discret, Noter, Couper widget, Ecrire msg
static const int8_t fns[AB_TOUCHES_FNS] = { KEYFN_MONITOR, KEYFN_NONE, KEYFN_SCAN, -1, KEYFN_POWER,
#if CONFIG_DUAL_WATCH
					    KEYFN_AB,
#else
					    -1,
#endif
					    -1, -1, -1 };
#endif
static ab_touches_t m;

// The setting of the key's press (UI_SET_KEY_FIRST + 2 * role, the side keys' roles first)
static uint8_t key_id(void)
{
	return (uint8_t)(UI_SET_KEY_FIRST + 2u * m.key);
}

static uint8_t current(void)
{
#if CONFIG_KEY_ASSIGN
	int32_t v = ui_svc_setting_get(key_id());
	for (uint8_t i = 0; i < AB_TOUCHES_FNS; i++)
		if (fns[i] >= 0 && fns[i] == v)
			return i;
#endif
	return 0xFF;
}

static void draw(void)
{
	m.cur = current();
	ab_touches_draw(&m);
}

static void enter(void)
{
	m.key = 0;
	m.cur = current();
	m.sel = m.cur < AB_TOUCHES_FNS ? m.cur : 0;
}

static void assign(void)
{
#if CONFIG_KEY_ASSIGN
	static char toast[40];
	uint8_t id = key_id();
	int8_t fn = fns[m.sel];
	if (m.key >= board.side_key_count || fn < 0 || !ui_svc_key_offered(id, fn)) {
		ui_toast("Pas encore sur la radio");
		return;
	}
	if (!ui_svc_setting_set(id, fn)) {
		ui_toast("Pas de sauvegarde : réessayer");
		return;
	}
	ui_apply_setting(id, fn);
	ui_svc_apply(id, fn);
	snprintf(toast, sizeof toast, "SK%u : %s", (unsigned)(m.key + 1u), ab_touches_fns[m.sel]);
	ui_toast(toast);
#else
	ui_toast("Pas encore sur la radio");
#endif
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			m.sel = (uint8_t)((m.sel + (ev->action == ACT_NAV_DOWN ? 1u : AB_TOUCHES_FNS - 1u)) % AB_TOUCHES_FNS);
		return true;
	case ACT_ENC_STEP:
		m.sel = (uint8_t)((m.sel + (ev->value > 0 ? 1u : AB_TOUCHES_FNS - 1u)) % AB_TOUCHES_FNS);
		return true;
	case ACT_NAV_LEFT:
		if (ev->gesture == GESTURE_PRESS && board.side_key_count > 1)
			m.key = (uint8_t)(1u - m.key);
		return true;
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS)
			assign();
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_APPS, 0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_touches_screen = {
	.name = "ab-touches", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
