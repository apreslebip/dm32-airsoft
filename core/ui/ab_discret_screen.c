// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The discreet mode on the radio: the backlight down to its lowest, the key beeps off and the LEDs dark
// (ui_svc_leds_dark) while this screen is up; the radio goes on listening and PTT still transmits. Back held goes
// Home without the screen seeing the key (ui_app_key), so Home has to call
// ab_discret_leave(); Back here leaves too, so the radio is never left dark with no way out
#include <stdio.h>
#include <string.h>
#include "ab_msg.h"
#include "ab_home.h"
#include "ab_pos.h"
#include "config.h"
#include "ui.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

static bool on;
static int32_t key_tones;	// the key beeps setting before

static void draw(void)
{
	static ab_discret_t m;
	const radio_view_t *v = ui_view();
	memset(&m, 0, sizeof m);
	char c = 'A';
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on && ui_st.dual.sel)
		c = 'B';
#endif
#if CONFIG_AB_POSITION
	m.pos = ab_pos_home_mark('A') != AB_GPS_NONE || ab_pos_home_mark('B') != AB_GPS_NONE;
#endif
	snprintf(m.ptt.pre, sizeof m.ptt.pre, "PTT sur ");
	m.ptt.card = c;
	snprintf(m.ptt.post, sizeof m.ptt.post, " %.*s", (int)(sizeof m.ptt.post - 2), v->ch.name);
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on) {
		uint8_t o = ui_st.dual.sel ? 0 : 1;
		snprintf(m.watch.pre, sizeof m.watch.pre, "Ecoute aussi ");
		m.watch.card = o ? 'B' : 'A';
		snprintf(m.watch.post, sizeof m.watch.post, " %.*s", (int)(sizeof m.watch.post - 2), ui_st.dual.pane[o].name);
		ab_discret_draw(&m);
		return;
	}
#endif
	if (ui_st.scanning) {
		snprintf(m.watch.pre, sizeof m.watch.pre, "Scan en cours : %.*s", (int)(sizeof m.watch.pre - 17), v->zone_name);
	} else {
		m.watch.card = c;
		snprintf(m.watch.post, sizeof m.watch.post, " seul");
	}
	ab_discret_draw(&m);
}

static void enter(void)
{
	if (on)
		return;
	on = true;
	key_tones = ui_svc_setting_get(UI_SET_KEY_TONES);
	ui_svc_apply(UI_SET_KEY_TONES, 0);
	ui_brightness_override(1);	// 0 is "no override": 1 % is the lowest
	ui_svc_leds_dark(true);
}

void ab_discret_leave(void)
{
	if (!on)
		return;
	on = false;
	ui_svc_apply(UI_SET_KEY_TONES, key_tones);
	ui_brightness_override(0);	// key beeps and LEDs stay off: FieldDM keeps them off everywhere (ui_app_init)
}

static bool key(const input_event_t *ev)
{
	if (ev->action == ACT_BACK && ev->gesture == GESTURE_PRESS) {
		ab_discret_leave();
		ui_go_home();
		ui_toast("Discret coupé");
	}
	return true;	// every other key does nothing here
}

const ui_scr_def_t ab_discret_screen = {
	.name = "ab-discret", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
