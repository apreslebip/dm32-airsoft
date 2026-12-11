// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Energie on the radio: the battery from the radio's view (volts, percent), then the receiver's battery saving, off or
// one of the radio core's three sleep lengths (radio_settings_t.rx_save); Up / Down or the knob move, OK picks the
// level and returns. A radio whose receiver can't sleep (no hal_radio_t.rx_sleep) takes Off only
#include <stdio.h>
#include <string.h>
#include "ab_set.h"
#include "board.h"
#include "radio/radio.h"
#include "ui_nav.h"
#include "ui_screens.h"

// The simulator's lengths, the radio core's: it sleeps RADIO_SAVE_SLEEP_MS (100 ms) once, twice or three times between
// listens (rx_save 1, 2, 3)
static const char *const names[AB_ENERGIE_ROWS] = { "Off", "1 · 100 ms", "2 · 200 ms", "3 · 300 ms" };
static const char *const descs[AB_ENERGIE_ROWS] = { "Toujours à l'écoute", "Courtes pauses d'écoute", "Bon compromis",
						    "Début d'appel coupé" };
static uint8_t sel;
static radio_settings_t rs;	// static: off the UI task's stack

static uint8_t current(void)
{
	radio_get_settings(&rs);
	return rs.rx_save < AB_ENERGIE_ROWS ? rs.rx_save : AB_ENERGIE_ROWS - 1;
}

static void draw(void)
{
	static ab_energie_t m;
	const radio_view_t *v = ui_view();
	memset(&m, 0, sizeof m);
	if (ui_st.no_battery) {
		snprintf(m.pct, sizeof m.pct, "Pas de batterie");
	} else {
		snprintf(m.volts, sizeof m.volts, "%u.%u V", (unsigned)(v->battery_mv / 1000u),
			 (unsigned)(v->battery_mv / 100u % 10u));
		snprintf(m.pct, sizeof m.pct, "%u %% · autonomie", (unsigned)v->battery_pct);
		snprintf(m.note, sizeof m.note, "à mesurer");
		m.fill = v->battery_pct;
	}
	m.sel = sel;
	m.cur = current();
	for (int i = 0; i < AB_ENERGIE_ROWS; i++) {
		snprintf(m.name[i], sizeof m.name[i], "%s", names[i]);
		snprintf(m.desc[i], sizeof m.desc[i], "%s", descs[i]);
	}
	ab_energie_draw(&m);
}

static void enter(void)
{
	sel = current();
}

static bool key(const input_event_t *ev)
{
	static char toast[32];
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			sel = (uint8_t)((sel + (ev->action == ACT_NAV_DOWN ? 1u : AB_ENERGIE_ROWS - 1u)) % AB_ENERGIE_ROWS);
		return true;
	case ACT_ENC_STEP:
		sel = (uint8_t)((sel + (ev->value > 0 ? 1u : AB_ENERGIE_ROWS - 1u)) % AB_ENERGIE_ROWS);
		return true;
	case ACT_SELECT:
		if (ev->gesture != GESTURE_PRESS)
			return true;
		if (sel != 0 && (board.radio == NULL || board.radio->rx_sleep == NULL)) {
			ui_toast("Economie absente de cette radio");
			return true;
		}
		// the radio core keeps it in the settings store (radio_set_settings)
		radio_get_settings(&rs);
		rs.rx_save = sel;
		radio_set_settings(&rs);
		ui_pop();
		snprintf(toast, sizeof toast, "Economie : %s", sel == 0 ? "Off" : sel == 1 ? "1" : sel == 2 ? "2" : "3");
		ui_toast(toast);
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(7);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_energie_screen = {
	.name = "ab-energie", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
