// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// What Après le bip's screens keep (CONFIG_AB_UI): the notes (frequencies noted from the scan, the scope, the
// counter), the quick messages of Texte, the FM radio's stations. Kept across power off (ab_store.c).
#ifndef AB_STORE_H
#define AB_STORE_H

#include <stdbool.h>
#include <stdint.h>

#define AB_NOTES_MAX	16
#define AB_NOTE_NAME	12
#define AB_QUICK_MAX	4
#define AB_QUICK_LEN	16
#define AB_STATIONS_MAX	8

typedef struct {
	uint32_t hz;			// 0 = empty
	uint16_t ctcss_dhz;		// CTCSS in tenths of Hz, 0 = none
	char name[AB_NOTE_NAME + 1];	// "" = none: the screen shows the time it was noted
	uint32_t when_s;		// seconds since start-up when noted (the radio has no clock)
} ab_note_t;

// Notes, newest first. ab_note_add puts a note first (the oldest goes when full; the same frequency is moved, not
// doubled); false only when it can't be kept
bool ab_note_add(uint32_t hz, uint16_t ctcss_dhz, const char *name);
uint8_t ab_note_count(void);
bool ab_note_get(uint8_t i, ab_note_t *out);
void ab_note_delete(uint8_t i);

// The quick messages of Texte: AB_QUICK_MAX texts, the simulator's until changed
const char *ab_quick_get(uint8_t i);
void ab_quick_set(uint8_t i, const char *text);

// The FM radio's stations, in MHz tenths order; ab_station_add keeps a frequency once
uint8_t ab_station_count(void);
uint32_t ab_station_get(uint8_t i);
bool ab_station_add(uint32_t hz);
void ab_station_delete(uint8_t i);

// Small settings of our screens (one byte each), kept with the rest
typedef enum {
	AB_PREF_THEME,			// the screens' color theme: 0 dark (default), 1 day, 2 night, 3 high contrast...
	AB_PREF_SK1,			// our function on SK1's press, 0 = the radio's own assignment
	AB_PREF_SK2,			// ... SK2's
	AB_PREF_IDENT,			// the radio's role and the position sent to the command post (ab_ident.h)
	AB_PREF_COUNT
} ab_pref_t;
uint8_t ab_pref_get(ab_pref_t p);
void ab_pref_set(ab_pref_t p, uint8_t v);

// A note's when_s for a note kept from before this power-on: its age is unknown (the radio has no clock)
#define AB_NOTE_EARLIER	0xFFFFFFFFu

// --- How the store is kept (ab_store.c holds it in RAM; on the radio ui_svc_ab_store.c keeps the lists in the
// codeplug settings area, keys CODEPLUG_KEY_UI_*, and the prefs in the settings store; elsewhere RAM only) ---
typedef enum { AB_LIST_NOTE, AB_LIST_QUICK, AB_LIST_STATION, AB_LIST_COUNT } ab_list_t;
#define AB_REC_MAX	18	// the longest record (a note)
// The size of list l (its keys), the record of its entry i as stored (its length, 0 when there is none: the key goes)
uint8_t ab_store_size(ab_list_t l);
uint8_t ab_store_record(ab_list_t l, uint8_t i, uint8_t *rec);
// A stored record or the prefs, taken at the first use (ab_store_load_hook); a record the store can't take is left
void ab_store_take(ab_list_t l, uint8_t i, const uint8_t *rec, int n);
void ab_store_take_prefs(const uint8_t *p, uint8_t n);
// Moves on at every change of a list; ab_store_saved(g) once the lists of generation g are kept
uint32_t ab_store_generation(void);
void ab_store_saved(uint32_t gen, bool ok);
// Forget what is in RAM and read the records again (the codeplug settings area was rewritten under the store)
void ab_store_reload(void);
// The UI's tick: writes the lists again when a write was held back (another flash write going on)
void ab_store_poll(void);
// Given by the radio's side (weak defaults in ab_store.c: RAM only). load: read every record and the prefs once;
// save: the lists changed, write them without waiting for the flash (false: not now, ab_store_poll tries again);
// pref: one pref changed
void ab_store_load_hook(void);
// Seconds since start-up, the clock of ab_note_t.when_s
uint32_t ab_store_now_s(void);
bool ab_store_save_hook(void);
void ab_store_pref_hook(ab_pref_t p, uint8_t v);

#endif
