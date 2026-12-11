// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Nom du canal on the radio: the current channel's name, typed with repeated presses of a digit key (2 ABC ... 9 WXYZ,
// 0 a space, the same key within 0.9 s the next letter), * erases the last letter. OK writes the name into the
// channel (the codeplug) and returns; Back returns without it
#include <stdio.h>
#include <string.h>
#include "ab_pickers.h"
#include "codeplug/codeplug.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define TAP_MS	900u
#define NAME_MAX_CH	12u	// the simulator's channel name: 12 characters (the codeplug keeps 16)

static char nm[CODEPLUG_NAME_LEN + 1];
static uint16_t number;		// the channel's codeplug number, 0: none (the VFO)
static uint8_t tap_key, tap_i;
static uint32_t tap_ms;
static channel_t ch;		// static: not on the UI task's stack
static zone_t z;

static void draw(void)
{
	ab_nom_draw(ui_view()->zone_name, nm);
}

static void enter(void)
{
	const radio_view_t *v = ui_view();
	number = 0;
	nm[0] = '\0';
	tap_key = 0;
	if (!v->vfo && codeplug_zone(v->zone_index, &z) && v->zone_pos < z.count &&
	    codeplug_channel(z.channels[v->zone_pos], &ch))
		number = z.channels[v->zone_pos];
	snprintf(nm, sizeof nm, "%s", number ? ch.name : v->ch.name);
}

static void tap(uint8_t d)
{
	static const char *const let[10] = { " ", "1", "ABC", "DEF", "GHI", "JKL", "MNO", "PQRS", "TUV", "WXYZ" };
	size_t n = strlen(nm);
	uint32_t now = ui_st.now_ms;
	if (n >= NAME_MAX_CH)		// at the limit nothing moves, not even the last letter's cycle
		return;
	if (tap_key == d + 1u && now - tap_ms < TAP_MS && n > 0) {
		tap_i++;
		nm[--n] = '\0';
	} else {
		tap_key = (uint8_t)(d + 1u);
		tap_i = 0;
	}
	tap_ms = now;
	const char *l = let[d];
	nm[n] = l[tap_i % strlen(l)];
	nm[n + 1] = '\0';
}

static void save(void)
{
	static char msg[48];
	if (number == 0 || !codeplug_channel(number, &ch)) {
		ui_toast("Canal introuvable");
		return;
	}
	snprintf(ch.name, sizeof ch.name, "%s", nm[0] ? nm : "SANS NOM");
	if (!ui_svc_write_channel(number, &ch, number)) {
		ui_toast("Ecriture en cours : réessayer");
		return;
	}
	snprintf(msg, sizeof msg, "Nom : %s", ch.name);
	ui_pop();
	ui_toast(msg);
}

static bool key(const input_event_t *ev)
{
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
		if (ev->gesture == GESTURE_PRESS)
			tap((uint8_t)(ev->action - ACT_DIGIT_0));
		return true;
	}
	switch (ev->action) {
	case ACT_QUICK:		// *
		if (ev->gesture == GESTURE_PRESS && nm[0]) {
			nm[strlen(nm) - 1] = '\0';
			tap_key = 0;
		}
		return true;
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS)
			save();
		return true;
	case ACT_NAV_UP:
	case ACT_NAV_DOWN:
	case ACT_ENC_STEP:
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_nom_screen = {
	.name = "ab-nom", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
