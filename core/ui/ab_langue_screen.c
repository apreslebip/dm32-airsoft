// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Langue on the radio: Français or English, the radio's language (Settings > Display > Language), switched at once;
// a language this image was built without says so. These pages stay in French: only the radio's own screens change
#include <string.h>
#include "ab_set.h"
#include "i18n.h"
#include "ui_nav.h"
#include "ui_svc.h"

static const char *const codes[2] = { "fr", "en" };
static ab_langue_t m;

// The language's index in the radio's list, lang_count() if it has none
static uint8_t find(const char *code)
{
	uint8_t i = 0;
	while (i < lang_count() && strcmp(lang_code(i), code) != 0)
		i++;
	return i;
}

static uint8_t current(void)
{
	for (uint8_t k = 0; k < 2; k++)
		if (find(codes[k]) == lang_current())
			return k;
	return 0xFF;
}

static void draw(void)
{
	m.cur = current();
	ab_langue_draw(&m);
}

static void enter(void)
{
	m.cur = current();
	m.sel = m.cur < 2 ? m.cur : 0;
}

static void choose(void)
{
	uint8_t i = find(codes[m.sel]);
	if (i >= lang_count() || !lang_built(i)) {
		ui_toast(m.sel == 0 ? "Français absent de cette version" : "English absent de cette version");
		return;
	}
	if (!ui_svc_setting_set(UI_SET_LANGUAGE, lang_value(i))) {
		ui_toast("Pas de sauvegarde : réessayer");
		return;
	}
	ui_apply_setting(UI_SET_LANGUAGE, lang_value(i));
	ui_pop();
	ui_toast(m.sel == 0 ? "Français" : "English");
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			m.sel = (uint8_t)(1u - m.sel);
		return true;
	case ACT_ENC_STEP:
		m.sel = (uint8_t)(1u - m.sel);
		return true;
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS)
			choose();
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(7);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_langue_screen = {
	.name = "ab-langue", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
