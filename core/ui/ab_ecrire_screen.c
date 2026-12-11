// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Ecrire on the radio: a message typed on the digit keys, a letter a press (2 ABC ... 9 WXYZ, 0 a space, 1 a one),
// 140 characters in DMR, 60 in FM (16 for a quick message); * erases the last one; OK goes on to Relire, or keeps
// the quick message being edited (in the store, ab_quick_set). Back returns to Texte
#include <string.h>
#include "ab_msg.h"
#include "hal_time.h"
#include "ui_nav.h"
#include "ui_screens.h"

#define TAP_MS		900	// the same key again within this: the next letter of the key

static uint8_t tap_key = 0xFF, tap_i;
static uint32_t tap_ms;

static void draw(void)
{
	static ab_ecrire_t m;
	memset(&m, 0, sizeof m);
	ab_msg_dest_line(&m.d, true, ab_msg_text);
	strcpy(m.text, ab_msg_text);
	strcpy(m.del_key, "*");
	ab_ecrire_draw(&m);
}

static void enter(void)
{
	tap_key = 0xFF;
}

static void type(uint8_t digit)
{
	static const char *const letters[10] = { " ", "1", "ABC", "DEF", "GHI", "JKL", "MNO", "PQRS", "TUV", "WXYZ" };
	size_t n = strlen(ab_msg_text), max = ab_msg_quick_edit >= 0 ? AB_QUICK_LEN : ab_msg_max();
	uint32_t now = hal_millis();
	const char *l = letters[digit];
	if (n >= max)		// at the limit nothing moves, not even the last letter's cycle (the simulator)
		return;
	if (digit == tap_key && now - tap_ms < TAP_MS && n > 0) {
		tap_i = (uint8_t)((tap_i + 1u) % strlen(l));
		ab_msg_text[n - 1] = l[tap_i];
	} else if (n < max) {
		tap_i = 0;
		ab_msg_text[n] = l[0];
		ab_msg_text[n + 1] = '\0';
	} else {
		return;
	}
	tap_key = digit;
	tap_ms = now;
}

static bool key(const input_event_t *ev)
{
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
		if (ev->gesture == GESTURE_PRESS)
			type((uint8_t)(ev->action - ACT_DIGIT_0));
		return true;
	}
	switch (ev->action) {
	case ACT_QUICK: {	// *: one character a press, as the simulator (held too)
		size_t n = strlen(ab_msg_text);
		if ((ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_LONG || ev->gesture == GESTURE_REPEAT) && n > 0)
			ab_msg_text[n - 1] = '\0';
		tap_key = 0xFF;
		return true;
	}
	case ACT_SELECT: {
		if (ev->gesture != GESTURE_PRESS)
			return true;
		const char *s = ab_msg_text;
		while (*s == ' ')
			s++;
		if (*s == '\0') {
			ui_toast("Message vide");
		} else if (ab_msg_quick_edit >= 0) {
			ab_quick_set((uint8_t)ab_msg_quick_edit, ab_msg_text);
			ab_msg_quick_edit = -1;
			ui_pop();
			ui_toast("Gardé");
		} else {
			ui_pop();
			ui_push(SCR_AB_RELIRE, 0);
		}
		return true;
	}
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_ecrire_screen = {
	.name = "ab-ecrire", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
