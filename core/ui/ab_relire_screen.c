// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Relire on the radio: the message and where it goes, before it leaves. The simulator sends on PTT, but PTT goes
// straight to the radio core (it keys the channel) and never reaches a screen's keys, so OK sends here. Back cancels
// to Texte
#include <string.h>
#include "ab_msg.h"
#include "ui_nav.h"
#include "ui_screens.h"

static void draw(void)
{
	static ab_relire_t m;
	memset(&m, 0, sizeof m);
	ab_msg_dest_line(&m.d, true, ab_msg_text);
	strcpy(m.text, ab_msg_text);
	strcpy(m.send_key, "OK");
	ab_relire_draw(&m);
}

static bool key(const input_event_t *ev)
{
	switch (ev->action) {
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS)
			(void)ab_msg_send();
		return true;
	case ACT_BACK:
		if (ev->gesture == GESTURE_PRESS) {
			ui_pop();
			ui_toast("Message annulé");
		}
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_relire_screen = {
	.name = "ab-relire", .flags = SF_FIELD, .key = key, .draw = draw,
};
