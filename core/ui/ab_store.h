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

#endif
