// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// The team as the radio hears it (CONFIG_AB_UI): every DMR caller whose call played (radio_view_t dmr.call while it
// plays, dmr.last after it), with when they were last heard, on which card, and the position their call carried
// (ETSI GPS Info LC, CONFIG_DMR_GPS) with the distance and bearing the radio computed from ours when it had one. The
// most recent AB_TEAM_HEARD are kept, in RAM only. The radio has no roles: the mission brings them in the simulator,
// nothing on the air does. Read by Equipe, Fiche, Home's team card and Texte's destinations
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "config.h"
#include "radio/radio.h"

#define AB_TEAM_HEARD	12

#define AB_TEAM_CARD_A	0x01u
#define AB_TEAM_CARD_B	0x02u

typedef struct {
	uint32_t id;			// DMR ID, 0: an empty slot
	char name[CODEPLUG_NAME_LEN + 1];	// the radio's name for the ID (contact, ID database), "" if none
	uint32_t heard_ms;		// when last heard (ui time)
	uint8_t cards;			// AB_TEAM_CARD_*: the cards they were heard on
	bool has_pos;			// a position with its distance from us
	uint32_t dist_m;
	uint16_t bearing;		// degrees from north, from us to them
	uint32_t pos_ms;		// when the position came
} ab_team_mate_t;

#if CONFIG_DMR
// A call that played: record its caller (card: AB_TEAM_CARD_*, when: the time it was heard)
void ab_team_heard(const radio_dmr_call_t *c, uint8_t card, uint32_t when_ms);
#endif
// The view's calls (the one playing, the last one) into the table: ab_view_tick does it
void ab_team_from_view(const radio_view_t *v, uint8_t card, uint32_t now_ms);
// The players heard, and the i-th of them by distance: those with a position first, nearest first, then the others,
// last heard first
uint8_t ab_team_count(void);
bool ab_team_get(uint8_t i, ab_team_mate_t *out);
bool ab_team_find(uint32_t id, ab_team_mate_t *out);
// The player's name as shown: their name, else "ID 2081234"
void ab_team_name(const ab_team_mate_t *m, char *out, uint8_t len);
// "120 m" / "12 km", and the bearing as one of the 8 points, French initials ("NE", "O")
void ab_team_dist(const ab_team_mate_t *m, char *out, uint8_t len);
const char *ab_team_dir(const ab_team_mate_t *m);
// "20 s" / "3 min" since ms
void ab_team_age(uint32_t since_ms, uint32_t now_ms, char *out, uint8_t len);
void ab_team_clear(void);		// forget everyone (tests)
