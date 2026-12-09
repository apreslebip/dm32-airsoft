// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Listes on the radio: Notes, Toutes, then the codeplug's zones with their channel counts; Up / Down move (the rows
// scroll past five), OK puts the zone on the card and returns Home, Back returns, P2 opens the apps
#include <stdio.h>
#include <string.h>
#include "ab_listes.h"
#include "codeplug/codeplug.h"
#include "ui_nav.h"
#include "ui_screens.h"

static uint16_t sel;

static uint16_t rows(void)
{
	return (uint16_t)(2u + codeplug_zone_count());
}

static void draw(void)
{
	static ab_listes_t m;
	memset(&m, 0, sizeof m);
#if CONFIG_DUAL_WATCH
	m.card = ui_st.dual.on && ui_st.dual.sel ? 'B' : 'A';
#else
	m.card = 'A';
#endif
	uint16_t n = rows(), first = sel >= AB_LISTES_MAX ? (uint16_t)(sel - AB_LISTES_MAX + 1u) : 0u;
	uint32_t total = 0;
	for (uint16_t z = 0; z < codeplug_zone_count(); z++) {
		zone_t zz;
		if (codeplug_zone(z, &zz))
			total += zz.count;
	}
	for (uint16_t r = first; r < n && m.n < AB_LISTES_MAX; r++) {
		uint8_t i = m.n++;
		if (r == 0) {
			snprintf(m.name[i], sizeof m.name[i], "Notes");
			snprintf(m.count[i], sizeof m.count[i], "0");
		} else if (r == 1) {
			snprintf(m.name[i], sizeof m.name[i], "Toutes");
			snprintf(m.count[i], sizeof m.count[i], "%lu", (unsigned long)total);
		} else {
			zone_t z;
			if (codeplug_zone((uint16_t)(r - 2u), &z)) {
				snprintf(m.name[i], sizeof m.name[i], "%s", z.name);
				snprintf(m.count[i], sizeof m.count[i], "%u", (unsigned)z.count);
			}
		}
		if (r == sel)
			m.sel = i;
	}
	ab_listes_draw(&m);
}

static void enter(void)
{
	sel = (uint16_t)(2u + ui_view()->zone_index);
	if (sel >= rows())
		sel = 0;
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	uint16_t n = rows();
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			sel = (uint16_t)((sel + (ev->action == ACT_NAV_DOWN ? 1u : n - 1u)) % n);
		return true;
	case ACT_ENC_STEP:
		sel = (uint16_t)((sel + (ev->value > 0 ? 1u : n - 1u)) % n);
		return true;
	case ACT_SELECT:
		if (ev->gesture != GESTURE_PRESS)
			return true;
		if (sel == 0)
			ui_push(SCR_AB_NOTES, 0);
		else if (sel == 1)
			ui_toast("Pas encore sur la radio");
		else {
			radio_req_zone((uint16_t)(sel - 2u));
			ui_go_home();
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

const ui_scr_def_t ab_listes_screen = {
	.name = "ab-listes", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
