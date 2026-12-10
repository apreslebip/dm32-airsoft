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
// The action each function sends, as keyassign.c's fn_action (the host UI tests run without keyassign.c)
static const uint8_t fn_sends[KEYFN_COUNT] = {
	[KEYFN_MONITOR] = ACT_MONITOR, [KEYFN_TALK_TARGET] = ACT_TALK_TARGET, [KEYFN_POWER] = ACT_POWER,
	[KEYFN_ZONE_UP] = ACT_ZONE_UP, [KEYFN_ZONE_DOWN] = ACT_ZONE_DOWN, [KEYFN_SCAN] = ACT_SCAN,
	[KEYFN_EMERGENCY] = ACT_EMERGENCY, [KEYFN_KEY_LOCK] = ACT_LOCK,
#if CONFIG_FM_TX_TONES
	[KEYFN_TONE_BURST] = ACT_TONE_BURST,
#endif
	[KEYFN_CALL_BACK] = ACT_CALL_BACK, [KEYFN_HOME_ZONE] = ACT_HOME_ZONE, [KEYFN_COPY_VFO] = ACT_COPY_VFO,
	[KEYFN_DUAL_WATCH] = ACT_DUAL_WATCH, [KEYFN_AB] = ACT_AB, [KEYFN_VFO_TOGGLE] = ACT_VFO_TOGGLE,
	[KEYFN_TALK_LABEL] = ACT_TALK_LABEL, [KEYFN_SCAN_SKIP] = ACT_SCAN_SKIP,
	[KEYFN_MONITOR_TOGGLE] = ACT_MONITOR_TOGGLE, [KEYFN_SPLIT] = ACT_SPLIT,
};

static uint8_t sends_fn(int32_t fn)
{
	return fn > KEYFN_DEFAULT && fn < KEYFN_COUNT ? fn_sends[fn] : (uint8_t)ACT_NONE;
}

// Functions a side key's press can carry for us: the least used ones, each only if no key of the board sends its
// action already and no other role holds it
#define CARRIERS	5
static const uint8_t carriers[CARRIERS] = { KEYFN_SPLIT, KEYFN_SCAN_SKIP, KEYFN_HOME_ZONE, KEYFN_TALK_LABEL,
					    KEYFN_CALL_BACK };

// What side key k does when Touches never set it (the simulator's S.kf, {sk1: Monitor, sk2: Scan}): KEYFN_DEFAULT
// the board's own (SK1's monitor), else a function ab_key_first runs in place of the board's
static const uint8_t sk_default[SIDE_KEYS] = { KEYFN_DEFAULT, KEYFN_SCAN };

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

// Held by a role other than k (press or long press), k's own long press left out
static bool held_elsewhere(uint8_t k, uint8_t fn)
{
	for (uint8_t id = UI_SET_KEY_FIRST; id <= UI_SET_KEY_LAST; id++)
		if (id != key_id(k) && id != key_id(k) + 1u && ui_svc_setting_get(id) == fn)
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
		if (!sent_by_board(fn_sends[fn]) && !held_elsewhere(k, fn) && ui_svc_key_offered(key_id(k), fn))
			return fn;
	}
	return KEYFN_DEFAULT;
}

// The action carrier fn sends, ACT_NONE when fn is no carrier
static uint8_t carrier_sends(int32_t fn)
{
	for (uint8_t i = 0; i < CARRIERS; i++)
		if (fn == carriers[i])
			return fn_sends[carriers[i]];
	return ACT_NONE;
}

// Side key k's entry in the board's key map, NULL none
static const keymap_entry_t *board_key(uint8_t k)
{
	for (uint8_t i = 0; i < board.keymap_len; i++)
		if (board.keymap[i].bit == board.side_keys[k])
			return &board.keymap[i];
	return NULL;
}

// Neither slot of side key k set: the key is as the board has it
static bool never_set(uint8_t k)
{
	return ui_svc_setting_get(key_id(k)) == KEYFN_DEFAULT && ui_svc_setting_get((uint8_t)(key_id(k) + 1u)) == KEYFN_DEFAULT;
}

// Side key k sends action now, on its press or its long press (the board's own for a slot not set)
static bool key_sends(uint8_t k, uint8_t action)
{
	const keymap_entry_t *m = board_key(k);
	int32_t p = ui_svc_setting_get(key_id(k)), h = ui_svc_setting_get((uint8_t)(key_id(k) + 1u));
	uint8_t s = p != KEYFN_DEFAULT ? sends_fn(p) : m != NULL ? m->short_action : (uint8_t)ACT_NONE;
	uint8_t l = h != KEYFN_DEFAULT ? sends_fn(h) : m != NULL && p == KEYFN_DEFAULT ? m->long_action : (uint8_t)ACT_NONE;
	return action != ACT_NONE && (s == action || l == action);
}

// The side key that sends action, -1 none or more than one
static int8_t which_key(uint8_t action)
{
	int8_t found = -1;
	for (uint8_t k = 0; k < SIDE_KEYS && k < board.side_key_count; k++) {
		if (!key_sends(k, action))
			continue;
		if (found >= 0)
			return -1;
		found = (int8_t)k;
	}
	return found;
}

// Something other than side key k may send action: another key of the board's map, or a role set to it (a home key
// on Home sends its function's action)
static bool sent_elsewhere(uint8_t k, uint8_t action)
{
	for (uint8_t i = 0; i < board.keymap_len; i++)
		if (board.keymap[i].bit != board.side_keys[k] &&
		    (board.keymap[i].short_action == action || board.keymap[i].long_action == action))
			return true;
	for (uint8_t id = UI_SET_KEY_FIRST; id <= UI_SET_KEY_LAST; id++)
		if (id != key_id(k) && id != key_id(k) + 1u && sends_fn(ui_svc_setting_get(id)) == action)
			return true;
	return false;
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
	uint8_t c = carrier(k);
	if (c == KEYFN_DEFAULT || !ab_sk_radio(k, c))
		return false;
	ab_pref_set(k == 0 ? AB_PREF_SK1 : AB_PREF_SK2, fn);
	return true;
#else
	(void)k;
	(void)fn;
	return false;
#endif
}

#if CONFIG_KEY_ASSIGN
// One slot of side key k (hold: its long press) set to fn, kept and handed on; false when not
static bool put(uint8_t k, bool hold, int32_t fn)
{
	uint8_t id = (uint8_t)(key_id(k) + (hold ? 1u : 0u));
	if (ui_svc_setting_get(id) == fn)
		return true;
	if (!ui_svc_setting_set(id, fn))
		return false;
	ui_apply_setting(id, fn);
	ui_svc_apply(id, fn);
	return true;
}
#endif

bool ab_sk_radio(uint8_t k, int32_t fn)
{
#if CONFIG_KEY_ASSIGN
	if (k >= SIDE_KEYS || k >= board.side_key_count || !ui_svc_key_offered(key_id(k), fn) || !put(k, false, fn))
		return false;
	// The long press does the same (one function per key, as the simulator has it): the board's long press would
	// stay otherwise (SK2's dual watch). Monitor's is the monitor held (Default); one a hold can't take, nothing
	int32_t hold = fn == KEYFN_MONITOR ? KEYFN_DEFAULT :
		       ui_svc_key_offered((uint8_t)(key_id(k) + 1u), fn) ? fn : KEYFN_NONE;
	(void)put(k, true, hold);	// the press is kept even if this one isn't
	return true;
#else
	(void)k;
	(void)fn;
	return false;
#endif
}

int32_t ab_sk_shown(uint8_t k)
{
#if CONFIG_KEY_ASSIGN
	if (k >= SIDE_KEYS || k >= board.side_key_count)
		return -1;
	if (!never_set(k))
		return ui_svc_setting_get(key_id(k));
	if (sk_default[k] != KEYFN_DEFAULT)
		return sk_default[k];
	// the board's own: the function that sends its press (a raw monitor key is Monitor)
	const keymap_entry_t *m = board_key(k);
	for (int32_t fn = KEYFN_DEFAULT + 1; m != NULL && fn < KEYFN_COUNT; fn++)
		if (fn_sends[fn] == m->short_action && m->short_action != ACT_NONE)
			return fn;
	return KEYFN_DEFAULT;
#else
	(void)k;
	return -1;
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
	bool act = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_LONG;	// once per press, short or held
	// Touches: a side key picks the key to set ("Appuyer sur la touche"), its function doesn't run. A monitor key's
	// squelch was opened by the input layer already, while it is held
	if (ui_frame()->scr == SCR_AB_TOUCHES) {
		int8_t k = which_key(ev->action);
		if (k >= 0) {
			if (act || ev->gesture == GESTURE_DOWN)
				ab_touches_pick((uint8_t)k);
			return true;
		}
	}
	for (uint8_t k = 0; k < SIDE_KEYS && k < board.side_key_count; k++) {
		uint8_t a = carrier_sends(ui_svc_setting_get(key_id(k)));
		if (a == ACT_NONE || ev->action != a)
			continue;
		uint8_t fn = ab_pref_get(k == 0 ? AB_PREF_SK1 : AB_PREF_SK2);
		if (fn == AB_SK_RADIO || fn >= AB_SK_COUNT)
			return false;	// the carrier set by hand in Settings > Keys: its own function
		if (act)
			run(fn);
		return true;		// its repeats too: the carrier's function never runs
	}
	// A side key Touches never set: the simulator's default in place of the board's (SK2: Scan, not A/B)
	for (uint8_t k = 0; k < SIDE_KEYS && k < board.side_key_count; k++) {
		const keymap_entry_t *m = board_key(k);
		if (sk_default[k] == KEYFN_DEFAULT || m == NULL || m->raw_edges || !never_set(k) ||
		    (ev->action != m->short_action && ev->action != m->long_action) || ev->action == ACT_NONE ||
		    sent_elsewhere(k, ev->action))
			continue;
		if (act && sk_default[k] == KEYFN_SCAN)
			ui_scan_toggle();
		return true;
	}
#else
	(void)ev;
#endif
	return false;
}
