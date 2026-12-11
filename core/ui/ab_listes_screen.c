// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Listes on the radio: Notes (the notes kept, ab_store.h), Toutes, then the codeplug's zones with their channel counts;
// Up / Down move (the rows scroll past five), OK puts the zone on the card the sub-title names (A, or B when B is
// selected in the dual watch: its first channel) and returns Home saying "Liste <name>"; Toutes returns Home saying
// "Liste Toutes" as the simulator does (it changes nothing there). Back returns, P2 opens the apps
#include <stdio.h>
#include <string.h>
#include "ab_listes.h"
#include "ab_store.h"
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
			snprintf(m.count[i], sizeof m.count[i], "%u", (unsigned)ab_note_count());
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

// The zone on the card the sub-title names: A's zone, or B's (its first channel) when B is selected
static void pick(uint16_t zi)
{
	static char msg[CODEPLUG_NAME_LEN + 8];
	static zone_t z;	// static: not on the UI task's stack
	if (!codeplug_zone(zi, &z))
		return;
	snprintf(msg, sizeof msg, "Liste %s", z.name);
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on && ui_st.dual.sel) {
		// B steps zone by zone to it (ui_dual_zone_step: the watch's own way to move B's zone)
		uint16_t n = codeplug_zone_count(), cur = ui_view()->zone_index;
		ui_go_home();
		for (uint16_t k = (uint16_t)((zi + n - cur % n) % n); k > 0; k--)
			if (!ui_dual_zone_step(1))
				return;
		ui_toast(msg);
		return;
	}
#endif
	radio_req_zone(zi);
	ui_go_home();
	ui_toast(msg);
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
		else if (sel == 1) {
			ui_go_home();
			ui_toast("Liste Toutes");
		} else
			pick((uint16_t)(sel - 2u));
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(3);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_listes_screen = {
	.name = "ab-listes", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
