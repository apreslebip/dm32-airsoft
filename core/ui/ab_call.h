// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The transmit and receive screens as the web simulator draws them (dm32/index.html, emission() and reception()): a
// band with the state and the time, the card of the channel with who is talked to (or who talks), its details, and the
// microphone or signal meter at the bottom
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "ab_home.h"

typedef struct {
	bool rx;			// RECEPTION (blue) instead of EMISSION (red)
	uint16_t seconds;		// the band's time: 0:05
	char card;			// 'A', 'B' or 'S'
	char list[AB_TEXT_MAX];
	char big[AB_TEXT_MAX];		// "GOLF" (transmit: after the arrow), "PAUL" (receive: before it)
	bool amber;			// transmit to one player alone (.big.am, .to.am): the large line and the "to" line amber
	bool arrow;			// the arrow: before big on transmit (→ GOLF), after it on receive (PAUL →)
	char to_em[AB_TEXT_MAX];	// the "to" line: its dim start ("Groupe", "parle à") ...
	char to[AB_TEXT_MAX];		// ... and the rest (" · 8 radios", " Golf")
	char tag_role[8];		// receive: the role in a box ("CHEF"), or ""
	char tag1[AB_TEXT_MAX];		// the tags line: "438.250" (and its small last digits) or "120 m NE"
	char tag1_sub[4];
	char tag2[AB_TEXT_MAX];		// "POWER MID", or ""
	bool tags_first;		// receive: the tags line above the "to" line
	char meter[AB_TEXT_MAX];	// "Micro", "Signal"
	uint8_t lit;			// of 16
	char tot[AB_TEXT_MAX];		// transmit: "sur 2:00" after "TOT", or "" (the line keeps its room)
	char key1[8], act1[AB_TEXT_MAX];	// the bar: "PTT" "Répondre"
	char key2[8], act2[AB_TEXT_MAX];	// and against the right edge: "SK1" "Paul seul", or ""
} ab_call_t;

void ab_call_draw(const ab_call_t *c);
