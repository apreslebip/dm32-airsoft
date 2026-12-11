// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The card's settings as the web simulator draws them (dm32/index.html, tiles()): the card's letter, list and mode with
// the REGLAGES badge, the channel's name large and its frequency, then a grid of tiles (a setting's name and its
// value), the selected one framed in the card's color, and a line that says what it is for
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "ab_home.h"

#define AB_TILES_MAX	9

typedef struct {
	char label[12];		// "Puiss."
	char value[AB_TEXT_MAX];	// "Moyenne"
	char vsub[4];		// a frequency's last digits ("00"): the value is then a frequency, smaller
	bool edit;		// the frequency being typed in the tile: value holds the digits typed (up to 6), drawn
				// as the simulator's tpl(): "446.0__" and the small "00", the blanks in blue
} ab_tile_t;

typedef struct {
	char card;			// 'A' or 'B'
	char head[AB_TEXT_MAX];		// "TACFOR RDS · DMR"
	char name[AB_TEXT_MAX];		// "GOLF"
	char freq[12], freq_sub[4];	// "438.250" "00"
	uint8_t n, sel;
	ab_tile_t t[AB_TILES_MAX];
	char hint[48];			// "Puissance d'emission"
	bool edit;			// a frequency is being typed: the bar says "* Effacer", "⌂ Annuler"
} ab_tiles_t;

void ab_tiles_draw(const ab_tiles_t *m);
