// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Affichage on the radio: Up / Down pick the theme, the backlight or the brightness, the knob changes it. The backlight
// time (Settings > Display > Backlight: dims after it, off after four times as long; Toujours never) and the brightness
// (Settings > Display > Brightness, 20 to 100 %) take effect at once. The knob previews a theme, OK applies it to our
// screens and keeps it (ab_store.h, AB_PREF_THEME)
#include <stdio.h>
#include "ab_set.h"
#include "ab_store.h"
#include "ui_nav.h"
#include "ui_svc.h"

static const int16_t bl_s[AB_AFF_BL] = { 1, 3, 5, 10, 20, 30, 60, 0 };	// ab_aff_bl_names, 0 never off
static ab_affichage_t m;

static void store(uint8_t id, int32_t v)
{
	if (ui_svc_setting_set(id, v)) {
		ui_apply_setting(id, v);
		ui_svc_apply(id, v);
	} else {
		ui_toast("Pas de sauvegarde : réessayer");
	}
}

static void draw(void)
{
	ab_affichage_draw(&m);
}

static void enter(void)
{
	m.sel = 0;
	m.theme = ab_theme_current();
	// the backlight's step: the one set, or the longest under it (a time set elsewhere; < 0 dims after -v)
	int32_t v = ui_svc_setting_get(UI_SET_BACKLIGHT_S);
	if (v < 0)
		v = -v;
	m.bl = AB_AFF_BL - 1;
	if (v != 0)
		for (uint8_t i = 0; i < AB_AFF_BL - 1; i++)
			if (bl_s[i] <= v)
				m.bl = i;
	int32_t pct = ui_svc_setting_get(UI_SET_BRIGHTNESS);
	int32_t l = (pct + 10) / 20 - 1;
	m.lum = (uint8_t)(l < 0 ? 0 : l >= AB_AFF_LUM ? AB_AFF_LUM - 1 : l);
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			m.sel = (uint8_t)((m.sel + (ev->action == ACT_NAV_DOWN ? 1u : 2u)) % 3u);
		return true;
	case ACT_ENC_STEP: {
		int d = ev->value > 0 ? 1 : -1;
		if (m.sel == 0) {
			m.theme = (uint8_t)((m.theme + d + AB_THEMES) % AB_THEMES);
		} else if (m.sel == 1) {
			m.bl = (uint8_t)((m.bl + d + AB_AFF_BL) % AB_AFF_BL);
			store(UI_SET_BACKLIGHT_S, bl_s[m.bl]);
		} else {
			m.lum = (uint8_t)((m.lum + d + AB_AFF_LUM) % AB_AFF_LUM);
			store(UI_SET_BRIGHTNESS, (m.lum + 1) * 20);
		}
		return true;
	}
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS && m.sel == 0) {
			static char toast[24];
			ab_theme_use(m.theme);
			ab_pref_set(AB_PREF_THEME, m.theme);
			snprintf(toast, sizeof toast, "Thème · %s", ab_theme_names[m.theme]);
			ui_toast(toast);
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

const ui_scr_def_t ab_affichage_screen = {
	.name = "ab-affichage", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
