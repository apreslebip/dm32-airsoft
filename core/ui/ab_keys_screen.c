// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// Our functions on the side keys (ab_keys.h) and ab_key_first (ab_hooks.h). Radio glue, not a drawing file: named
// _screen.c so tools/apreslebip_check.py leaves it out of its drawing-only build
#include <stdio.h>
#include "ab_hooks.h"
#include "ab_keys.h"
#include "ab_store.h"
#include "ab_theme.h"
#include "board.h"
#include "input/keyassign.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define SIDE_KEYS	2	// AB_PREF_SK1, AB_PREF_SK2

#if CONFIG_KEY_ASSIGN
// Functions a side key's press can carry for us, with the action each sends (keyassign.c's fn_action; the host UI
// tests run without keyassign.c): the least used ones, each only if no key of the board sends its action already and
// no other role holds it
#define CARRIERS	5
static const uint8_t carriers[CARRIERS] = { KEYFN_SPLIT, KEYFN_SCAN_SKIP, KEYFN_HOME_ZONE, KEYFN_TALK_LABEL,
					    KEYFN_CALL_BACK };
static const uint8_t carrier_action[CARRIERS] = { ACT_SPLIT, ACT_SCAN_SKIP, ACT_HOME_ZONE, ACT_TALK_LABEL, ACT_CALL_BACK };

static uint8_t key_id(uint8_t k)
{
	return (uint8_t)(UI_SET_KEY_FIRST + 2u * k);
}

static bool sent_by_board(uint8_t action)
{
	for (uint8_t i = 0; i < board.keymap_len; i++)
		if (board.keymap[i].short_action == action || board.keymap[i].long_action == action)
			return true;
	return false;
}

// Held by a role other than k, press or long press
static bool held_elsewhere(uint8_t k, uint8_t fn)
{
	for (uint8_t id = UI_SET_KEY_FIRST; id <= UI_SET_KEY_LAST; id++)
		if (id != key_id(k) && ui_svc_setting_get(id) == fn)
			return true;
	return false;
}

// Side key k's carrier: the one it has, or a free one; KEYFN_DEFAULT none
static uint8_t carrier(uint8_t k)
{
	int32_t have = ui_svc_setting_get(key_id(k));
	for (uint8_t i = 0; i < CARRIERS; i++)
		if (have == carriers[i])
			return carriers[i];
	for (uint8_t i = 0; i < CARRIERS; i++) {
		uint8_t fn = carriers[i];
		if (!sent_by_board(carrier_action[i]) && !held_elsewhere(k, fn) && ui_svc_key_offered(key_id(k), fn))
			return fn;
	}
	return KEYFN_DEFAULT;
}

// The action carrier fn sends, ACT_NONE when fn is no carrier
static uint8_t carrier_sends(int32_t fn)
{
	for (uint8_t i = 0; i < CARRIERS; i++)
		if (fn == carriers[i])
			return carrier_action[i];
	return ACT_NONE;
}
#endif

uint8_t ab_sk_get(uint8_t k)
{
#if CONFIG_KEY_ASSIGN
	if (k >= SIDE_KEYS || k >= board.side_key_count)
		return AB_SK_RADIO;
	uint8_t fn = ab_pref_get(k == 0 ? AB_PREF_SK1 : AB_PREF_SK2);
	// ours only while the key still sends its carrier (Settings > Keys may have changed it since)
	if (fn >= AB_SK_COUNT || carrier_sends(ui_svc_setting_get(key_id(k))) == ACT_NONE)
		return AB_SK_RADIO;
	return fn;
#else
	(void)k;
	return AB_SK_RADIO;
#endif
}

bool ab_sk_set(uint8_t k, uint8_t fn)
{
#if CONFIG_KEY_ASSIGN
	if (k >= SIDE_KEYS || k >= board.side_key_count || fn == AB_SK_RADIO || fn >= AB_SK_COUNT)
		return false;
	uint8_t c = carrier(k), id = key_id(k);
	if (c == KEYFN_DEFAULT)
		return false;
	if (ui_svc_setting_get(id) != c) {
		if (!ui_svc_setting_set(id, c))
			return false;
		ui_apply_setting(id, c);
		ui_svc_apply(id, c);
	}
	ab_pref_set(k == 0 ? AB_PREF_SK1 : AB_PREF_SK2, fn);
	return true;
#else
	(void)k;
	(void)fn;
	return false;
#endif
}

void ab_sk_clear(uint8_t k)
{
	if (k < SIDE_KEYS)
		ab_pref_set(k == 0 ? AB_PREF_SK1 : AB_PREF_SK2, AB_SK_RADIO);
}

#if CONFIG_KEY_ASSIGN
// Noter: A's frequency, and its CTCSS on FM
static void note_a(void)
{
	const radio_view_t *v = ui_view();
	uint32_t hz = v->ch.rx_hz;
	uint16_t tone = v->ch.mode == RADIO_MODE_FM && v->ch.rx_tone.type == TONE_CTCSS ? v->ch.rx_tone.value : 0;
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on) {
		if (ui_st.dual.sel == 0) {
			const radio_view_t *a = ui_dual_view(v);
			hz = a->ch.rx_hz;
			tone = a->ch.mode == RADIO_MODE_FM && a->ch.rx_tone.type == TONE_CTCSS ? a->ch.rx_tone.value : 0;
		} else {
			hz = ui_st.dual.pane[0].rx_hz;	// A's pane keeps no tone
			tone = 0;
		}
	}
#endif
	static char noted[24];
	if (hz != 0 && ab_note_add(hz, tone, "")) {
		snprintf(noted, sizeof noted, "Noté · n° %u", (unsigned)ab_note_count());
		ui_toast(noted);
	} else {
		ui_toast("Pas de place pour la note");
	}
}

// Couper widget: what sits under A goes, as Quoi sous A ? > Rien (the radio can't mute B alone)
static void widget_off(void)
{
	bool any = ui_st.scanning;
#if CONFIG_DUAL_WATCH
	any = any || ui_st.dual.on;
	if (ui_st.dual.on)
		ui_dual_stop();
#endif
	if (!any) {
		ui_toast("Pas de widget");
		return;
	}
	if (ui_st.scanning) {
		(void)ui_svc_scan(false);
		ui_st.scanning = false;
	}
	ui_toast("A seul");
}

static void run(uint8_t fn)
{
	uint8_t top = ui_frame()->scr;
	switch (fn) {
	case AB_SK_DISCRET:
		if (top != SCR_AB_DISCRET)
			ui_push(SCR_AB_DISCRET, 0);
		break;
	case AB_SK_NOTER:
		note_a();
		break;
	case AB_SK_WIDGET:
		widget_off();
		break;
	case AB_SK_ECRIRE:
		if (top != SCR_AB_ECRIRE)
			ui_push(SCR_AB_ECRIRE, 0);
		break;
	default:
		break;
	}
}

#endif

bool ab_key_first(const input_event_t *ev)
{
	static bool themed;
	if (!themed) {		// the theme kept, in case nothing applied it at start-up (ab_theme_use)
		themed = true;
		ab_theme_use(ab_pref_get(AB_PREF_THEME));
	}
#if CONFIG_KEY_ASSIGN
	if (ui_st.locked)
		return false;	// the key lock stops it as it stops the carrier's own function
	for (uint8_t k = 0; k < SIDE_KEYS && k < board.side_key_count; k++) {
		uint8_t a = carrier_sends(ui_svc_setting_get(key_id(k)));
		if (a == ACT_NONE || ev->action != a)
			continue;
		uint8_t fn = ab_pref_get(k == 0 ? AB_PREF_SK1 : AB_PREF_SK2);
		if (fn == AB_SK_RADIO || fn >= AB_SK_COUNT)
			return false;	// the carrier set by hand in Settings > Keys: its own function
		if (ev->gesture == GESTURE_PRESS)
			run(fn);
		return true;		// its long press and repeats too: the carrier's function never runs
	}
#else
	(void)ev;
#endif
	return false;
}
