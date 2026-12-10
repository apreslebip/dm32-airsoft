// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// Our functions on the side keys (Réglages > Touches): what the radio's key assignment has no function for. The side
// key's press is given a function no other key sends (its "carrier", core/input/keyassign.h), so its action tells
// which side key it was; ab_key_first (ab_keys_screen.c) then runs ours, kept in AB_PREF_SK1 / SK2 (ab_store.h)
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum {
	AB_SK_RADIO,		// the radio's own assignment
	AB_SK_DISCRET,		// open discreet mode
	AB_SK_NOTER,		// note A's frequency and tone
	AB_SK_WIDGET,		// stop what sits under A (dual watch B or the scan)
	AB_SK_ECRIRE,		// write a message
	AB_SK_COUNT
} ab_sk_fn_t;

// Our function on side key k (0 SK1, 1 SK2), AB_SK_RADIO when the key has the radio's
uint8_t ab_sk_get(uint8_t k);
// Give side key k our function fn; false when the radio can't (no key assignment, no free carrier, not saved)
bool ab_sk_set(uint8_t k, uint8_t fn);
// The key has the radio's assignment again (Touches set one): ours is dropped
void ab_sk_clear(uint8_t k);
// Give side key k the radio's function fn (KEYFN_*) on its press and its long press alike; false when it can't
bool ab_sk_radio(uint8_t k, int32_t fn);
// The radio's function side key k has, as Touches shows it: its press, or when Touches never set the key the
// simulator's default (SK1 the board's own, Monitor on the DM-32; SK2 Scan, which ab_key_first runs); -1 none
int32_t ab_sk_shown(uint8_t k);
// Touches on top: side key k was pressed, it is now the key being set (ab_touches_screen.c)
void ab_touches_pick(uint8_t k);
