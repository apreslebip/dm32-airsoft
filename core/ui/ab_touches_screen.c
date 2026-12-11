// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Touches on the radio: what a press of SK1 or SK2 does, its long press the same (ab_keys.h: kept in our prefs, the
// key map built from them). A press of the key itself picks it (ab_key_first), as P1 does, Up / Down or the knob move,
// OK assigns. Discret, Noter, Couper widget and Ecrire msg are ours, the others the radio's functions (KEYFN_*)
#include <stdio.h>
#include "ab_keys.h"
#include "ab_set.h"
#include "board.h"
#include "input/keyassign.h"
#include "ui_nav.h"
#include "ui_svc.h"

#if CONFIG_KEY_ASSIGN
// ab_touches_fns as KEYFN_*, -1 ours (ours[]) or none on this build
static const int8_t fns[AB_TOUCHES_FNS] = { KEYFN_MONITOR, KEYFN_NONE, KEYFN_SCAN, -1, KEYFN_POWER,
#if CONFIG_DUAL_WATCH
					    KEYFN_AB,
#else
					    -1,
#endif
					    -1, -1, -1 };
#endif
// ab_touches_fns as ours (ab_sk_fn_t), AB_SK_RADIO for the radio's
static const uint8_t ours[AB_TOUCHES_FNS] = { AB_SK_RADIO, AB_SK_RADIO, AB_SK_RADIO, AB_SK_DISCRET, AB_SK_RADIO, AB_SK_RADIO,
					      AB_SK_NOTER, AB_SK_WIDGET, AB_SK_ECRIRE };
static ab_touches_t m;

static uint8_t current(void)
{
	uint8_t o = ab_sk_get(m.key);
	for (uint8_t i = 0; o != AB_SK_RADIO && i < AB_TOUCHES_FNS; i++)
		if (ours[i] == o)
			return i;
#if CONFIG_KEY_ASSIGN
	int32_t v = ab_sk_shown(m.key);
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
	m.sel = 0;		// the simulator's go('touches', 0): the first row
}

static void assign(void)
{
#if CONFIG_KEY_ASSIGN
	static char toast[40];
	bool ok = ours[m.sel] != AB_SK_RADIO ? ab_sk_set(m.key, ours[m.sel]) : fns[m.sel] >= 0 && ab_sk_radio(m.key, fns[m.sel]);
	if (!ok) {
		ui_toast("Pas possible sur cette touche");
		return;
	}
	snprintf(toast, sizeof toast, "SK%u : %s", (unsigned)(m.key + 1u), ab_touches_fns[m.sel]);
	ui_toast(toast);
#else
	ui_toast("Touches fixes dans cette version");
#endif
}

void ab_touches_pick(uint8_t k)
{
	if (k < board.side_key_count && k < 2)
		m.key = k;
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
			ui_go_apps(7);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_touches_screen = {
	.name = "ab-touches", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
