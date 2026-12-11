// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Nouvelle fréq. (a frequency typed on Home: listen, or save it in lists): ab_nf.c draws it, ab_nf_screen.c runs it.
// The steps keep the simulator's numbers: 1 the frequency, 2 listen or save, 3 the name, 6 the mode; FM then 4 the
// CTCSS, DMR 7 the color code and 8 the timeslot; 5 the lists. Six steps in FM, seven in DMR
#pragma once
#include "ab_field.h"

#define AB_NF_LISTS	3	// list rows shown at once (step 5), the save row after them

typedef struct {
	uint8_t step;			// 1..8, in the order 1 2 3 6 (4 | 7 8) 5
	bool dmr;			// the mode chosen at step 6
	char card;			// 'A' or 'B'
	char d[7];			// the digits typed, up to 6 ("446093" is 446.093)
	char name[17];
	char ct[8];			// "88.5", "" none
	uint8_t cc, ts;			// DMR: color code 0..15, timeslot 1 or 2
	uint8_t sel;			// steps 2, 6, 8: the upper or lower choice; step 5: a list row, or nl for the save row
	uint8_t nl;			// step 5: list rows
	char list[AB_NF_LISTS][AB_TEXT_MAX];
	bool on[AB_NF_LISTS];
} ab_nf_t;

void ab_nf_draw(const ab_nf_t *m);

// The name being typed (.nmw, Nom du canal and step 3): from y, a card framed in its color ('A' blue, 'B' amber), its
// letter and head, the name 40 px bold and the cursor after it. Returns its bottom
int32_t ab_name_card(int32_t y, char card, const char *head, const char *name);
// The keypad's letters under it (.hint .kp), three columns from top, and "* effacer" a line after them when erase
void ab_keypad(int32_t top, bool erase);
// Open the wizard on a frequency to save (Notes > Ranger): ab_nf_preset, then ui_push(SCR_AB_NF, AB_NF_FROM_NOTE)
#define AB_NF_FROM_NOTE	0xFFFFu
// ... or on A's frequency (Home, P2 held): at its name too, but the first list ticked, as the simulator's [1,0,0]
#define AB_NF_FROM_A	0xFFFEu
void ab_nf_preset(uint32_t hz, uint16_t ctcss_dhz);
