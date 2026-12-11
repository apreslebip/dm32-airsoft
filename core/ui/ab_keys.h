// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// SK1 and SK2 as Réglages > Touches sets them. The choice is kept in AB_PREF_SK1 / SK2 (ab_store.h, the settings
// store: across power off and firmware updates), never in the codeplug: the key map is built from it at start-up and
// at each change (ab_keys_map), whatever the codeplug's quick-key slots say. One function per key, on its press and its
// long press alike. Ours (Discret, Noter, ...) send an action no other key sends (their "carrier"), so the action tells
// which side key it was; ab_key_first (ab_keys_screen.c) then runs ours
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "input/input.h"

typedef enum {
	AB_SK_RADIO,		// the radio's own assignment
	AB_SK_DISCRET,		// open discreet mode
	AB_SK_NOTER,		// note A's frequency and tone
	AB_SK_WIDGET,		// stop what sits under A (dual watch B or the scan)
	AB_SK_ECRIRE,		// write a message
	AB_SK_COUNT
} ab_sk_fn_t;

// Our function on side key k (0 SK1, 1 SK2), AB_SK_RADIO when the key has one of the radio's
uint8_t ab_sk_get(uint8_t k);
// Give side key k our function fn; false when the radio can't (no key assignment, no free carrier)
bool ab_sk_set(uint8_t k, uint8_t fn);
// Give side key k the radio's function fn (KEYFN_*) on its press and its long press alike; false when it can't
bool ab_sk_radio(uint8_t k, int32_t fn);
// The radio's function side key k has (KEYFN_*): the one Touches set, or when Touches never set the key the
// simulator's default (SK1 Monitor, SK2 Scan); KEYFN_DEFAULT when it has ours, -1 no such key
int32_t ab_sk_shown(uint8_t k);
// The side key that sent ev (0 SK1, 1 SK2), whatever its function: -1 none, or a key no side key alone sends
int8_t ab_sk_of(const input_event_t *ev);
// ev is the press (short or held) of a side key set to our function fn
bool ab_sk_is(const input_event_t *ev, uint8_t fn);
// Touches on top: side key k was pressed, it is now the key being set (ab_touches_screen.c)
void ab_touches_pick(uint8_t k);
