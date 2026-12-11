// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// Our functions on the side keys (ab_keys.h) and ab_key_first (ab_hooks.h). Radio glue, not a drawing file: named
// _screen.c so tools/apreslebip_check.py leaves it out of its drawing-only build
#include <stdio.h>
#include "ab_hooks.h"
#include "ab_home_radio.h"
#include "ab_keys.h"
#include "ab_msg.h"
#include "ab_store.h"
#include "ab_theme.h"
#include "board.h"
#include "input/keyassign.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define SIDE_KEYS	2	// AB_PREF_SK1, AB_PREF_SK2
// A pref with this bit holds the radio's function (KEYFN_*) in the bits below; without it, ours (ab_sk_fn_t); 0 never set
#define PREF_RADIO	0x80u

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

// Actions a side key set to one of our functions sends, its "carrier": the least used ones, each only if no other key
// of the board sends it (a home key set to it neither). SK1 takes the first free, SK2 the next
#define CARRIERS	5
static const uint8_t carriers[CARRIERS] = { KEYFN_SPLIT, KEYFN_SCAN_SKIP, KEYFN_HOME_ZONE, KEYFN_TALK_LABEL,
					    KEYFN_CALL_BACK };

// What side key k does when Touches never set it: the simulator's S.kf, {sk1: Monitor, sk2: Scan}
static const uint8_t sk_default[SIDE_KEYS] = { KEYFN_MONITOR, KEYFN_SCAN };

static ab_pref_t pref_of(uint8_t k)
{
	return k == 0 ? AB_PREF_SK1 : AB_PREF_SK2;
}

static bool is_side_key(uint8_t bit)
{
	for (uint8_t k = 0; k < board.side_key_count; k++)
		if (board.side_keys[k] == bit)
			return true;
	return false;
}

// fn's action may come from somewhere other than SK1 / SK2: another key of the board's map, or a home key's role set to
// it (on Home a home key sends its function's action)
static bool sent_elsewhere(uint8_t action)
{
	for (uint8_t i = 0; i < board.keymap_len; i++)
		if (!is_side_key(board.keymap[i].bit) &&
		    (board.keymap[i].short_action == action || board.keymap[i].long_action == action))
			return true;
	for (uint8_t id = (uint8_t)(UI_SET_KEY_FIRST + 2u * board.side_key_count); id <= UI_SET_KEY_LAST; id++) {
		int32_t fn = ui_svc_setting_get(id);
		if (fn > KEYFN_DEFAULT && fn < KEYFN_COUNT && fn_sends[fn] == action)
			return true;
	}
	return false;
}

// Side key k's carrier action, ACT_NONE when none is free
static uint8_t carrier(uint8_t k)
{
	uint8_t free = 0;
	for (uint8_t i = 0; i < CARRIERS; i++) {
		uint8_t a = fn_sends[carriers[i]];
		if (sent_elsewhere(a))
			continue;
		if (free++ == k)
			return a;
	}
	return ACT_NONE;
}

// The radio's function side key k has from Touches (its pref, else the default), KEYFN_DEFAULT when it has ours
static uint8_t radio_fn(uint8_t k)
{
	uint8_t v = ab_pref_get(pref_of(k));
	if (v == 0)
		return sk_default[k];
	if ((v & PREF_RADIO) == 0)
		return v < AB_SK_COUNT && carrier(k) != ACT_NONE ? (uint8_t)KEYFN_DEFAULT : sk_default[k];
	uint8_t fn = (uint8_t)(v & ~PREF_RADIO);
	return ui_svc_key_offered((uint8_t)(UI_SET_KEY_FIRST + 2u * k), fn) ? fn : sk_default[k];
}

// What side key k sends: on its press and its long press, or as raw edges (a monitor key)
typedef struct {
	uint8_t press, hold;
	bool raw;
} sends_t;

static sends_t key_sends(uint8_t k)
{
	sends_t s = { ACT_NONE, ACT_NONE, false };
	uint8_t fn = radio_fn(k);
	if (fn == KEYFN_DEFAULT) {		// ours: its carrier, press and hold alike
		s.press = s.hold = carrier(k);
	} else if (fn == KEYFN_MONITOR) {	// the squelch open for as long as the key is held
		s.press = s.hold = ACT_MONITOR;
		s.raw = true;
	} else {				// one function per key, as the simulator has it: the long press does the same
		s.press = fn_sends[fn];
		s.hold = ui_svc_key_offered((uint8_t)(UI_SET_KEY_FIRST + 2u * k + 1u), fn) ? fn_sends[fn] : (uint8_t)ACT_NONE;
	}
	return s;
}

// The side key that sends action, -1 none or more than one
static int8_t which_key(uint8_t action)
{
	int8_t found = -1;
	for (uint8_t k = 0; k < SIDE_KEYS && k < board.side_key_count; k++) {
		sends_t s = key_sends(k);
		if (action == ACT_NONE || (s.press != action && s.hold != action))
			continue;
		if (found >= 0)
			return -1;
		found = (int8_t)k;
	}
	return found;
}

// Our function side key k runs on action, AB_SK_RADIO none
static uint8_t ours_on(uint8_t k, uint8_t action)
{
	uint8_t v = ab_pref_get(pref_of(k));
	if (v == 0 || (v & PREF_RADIO) != 0 || v >= AB_SK_COUNT || action == ACT_NONE || carrier(k) != action)
		return AB_SK_RADIO;
	return v;
}

// The pref changed: the key map follows at once
static void set_pref(uint8_t k, uint8_t v)
{
	ab_pref_set(pref_of(k), v);
	ui_svc_keys_apply();
}
#endif

void ab_keys_map(keymap_entry_t *map, uint8_t n)
{
#if CONFIG_KEY_ASSIGN
	for (uint8_t k = 0; k < SIDE_KEYS && k < board.side_key_count; k++) {
		sends_t s = key_sends(k);
		for (uint8_t i = 0; i < n; i++) {
			if (map[i].bit != board.side_keys[k])
				continue;
			map[i].short_action = s.press;
			map[i].long_action = s.hold;
			map[i].raw_edges = s.raw;
			map[i].repeat = false;
			break;
		}
	}
#else
	(void)map;
	(void)n;
#endif
}

uint8_t ab_sk_get(uint8_t k)
{
#if CONFIG_KEY_ASSIGN
	if (k >= SIDE_KEYS || k >= board.side_key_count || radio_fn(k) != KEYFN_DEFAULT)
		return AB_SK_RADIO;
	return ab_pref_get(pref_of(k));
#else
	(void)k;
	return AB_SK_RADIO;
#endif
}

bool ab_sk_set(uint8_t k, uint8_t fn)
{
#if CONFIG_KEY_ASSIGN
	if (k >= SIDE_KEYS || k >= board.side_key_count || fn == AB_SK_RADIO || fn >= AB_SK_COUNT || carrier(k) == ACT_NONE)
		return false;
	set_pref(k, fn);
	return true;
#else
	(void)k;
	(void)fn;
	return false;
#endif
}

bool ab_sk_radio(uint8_t k, int32_t fn)
{
#if CONFIG_KEY_ASSIGN
	if (k >= SIDE_KEYS || k >= board.side_key_count || fn <= KEYFN_DEFAULT || fn >= KEYFN_COUNT ||
	    !ui_svc_key_offered((uint8_t)(UI_SET_KEY_FIRST + 2u * k), fn))
		return false;
	set_pref(k, (uint8_t)(PREF_RADIO | (uint8_t)fn));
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
	return radio_fn(k);
#else
	(void)k;
	return -1;
#endif
}

int8_t ab_sk_of(const input_event_t *ev)
{
#if CONFIG_KEY_ASSIGN
	return which_key(ev->action);
#else
	(void)ev;
	return -1;
#endif
}

bool ab_sk_is(const input_event_t *ev, uint8_t fn)
{
#if CONFIG_KEY_ASSIGN
	if (fn == AB_SK_RADIO || (ev->gesture != GESTURE_PRESS && ev->gesture != GESTURE_LONG))
		return false;
	for (uint8_t k = 0; k < SIDE_KEYS && k < board.side_key_count; k++)
		if (ours_on(k, ev->action) == fn)
			return true;
	return false;
#else
	(void)ev;
	(void)fn;
	return false;
#endif
}
#if CONFIG_KEY_ASSIGN
// Noter, as the simulator's skAct: only what the scan stopped on, else "Pas de fréquence à noter"; the scan goes on
static void note_a(void)
{
	const radio_view_t *v = ui_view();
	if (!ui_st.scanning || !ab_scan_hit(v, &ui_st)) {
		ui_toast("Pas de fréquence à noter");
		return;
	}
	uint16_t tone = v->ch.mode == RADIO_MODE_FM && v->ch.rx_tone.type == TONE_CTCSS ? v->ch.rx_tone.value : 0;
	static char noted[24];
	if (v->ch.rx_hz != 0 && ab_note_add(v->ch.rx_hz, tone, "")) {
		(void)ui_svc_scan_skip();
		snprintf(noted, sizeof noted, "Noté · n° %u", (unsigned)ab_note_count());
		ui_toast(noted);
	} else {
		ui_toast("Pas de place pour la note");
	}
}

// Couper widget, as the simulator: the widget's sound cut and back (the toast of Home's *), nothing stops
static void widget_mute(void)
{
	bool any = ui_st.scanning;
#if CONFIG_DUAL_WATCH
	any = any || ui_st.dual.on;
#endif
	if (!any) {
		ui_toast("Pas de widget");
		return;
	}
	ab_widget_mute_set(!ab_widget_muted());
	ui_toast(ab_widget_muted() ? "Son du widget coupé" : "Son du widget remis");
}

// Ecrire msg: refused in FM on A, else Ecrire to A's target (Texte under it builds the destination, as the simulator's
// tCard A)
static void write_msg(void)
{
	if (ui_view()->ch.mode != RADIO_MODE_DMR) {
		ui_toast("Pas de texte en FM");
		return;
	}
	ui_push(SCR_AB_TEXTE, 0);
	ab_texte_select(4);
	ab_msg_text[0] = '\0';
	ab_msg_quick_edit = -1;
	ui_push(SCR_AB_ECRIRE, 0);
}

// Ours run on Home only (the simulator's key() gives skAct to case 'home' alone)
static void run(uint8_t fn)
{
	if (ui_depth() != 0)
		return;
	switch (fn) {
	case AB_SK_DISCRET:	// opens discreet mode; only Back held leaves it (ab_discret_wake)
		ui_push(SCR_AB_DISCRET, 0);
		break;
	case AB_SK_NOTER:
		note_a();
		break;
	case AB_SK_WIDGET:
		widget_mute();
		break;
	case AB_SK_ECRIRE:
		write_msg();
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
	ab_ptt_sound(ev);	// Son PTT: the card's tick as PTT goes down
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
		uint8_t fn = ours_on(k, ev->action);
		if (fn == AB_SK_RADIO)
			continue;
		if (act)
			run(fn);
		return true;		// its repeats too: the carrier's function never runs
	}
#else
	(void)ev;
#endif
	return false;
}
