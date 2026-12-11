// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The list screens around the card (ab_pickers.c draws them, ab_<screen>_screen.c run them on the radio): Notes, the
// channel of A (A · canal) and of B, what sits under A, what the scan sweeps, a channel's name, who DMR voice goes to
#pragma once
#include "ab_ds.h"

#define AB_PK_ROWS	5	// the rows a screen shows at once (46 px each: five above the bar)

// A row as the simulator's ROW() draws it: a tag in a box on the left ("DMR", "GRP"), its name 16 px bold (with
// small digits after it), a value against the right edge (with small digits after it: a frequency's last ones), and
// under the name a second line when sub is set (the value then sits on that line)
typedef struct {
	char tag[8];
	char name[AB_TEXT_MAX];
	char name_sub[4];
	char right[AB_TEXT_MAX];
	char right_sub[4];
	char sub[AB_TEXT_MAX];
	bool cur;		// the value in blue ("actuel")
} ab_pk_row_t;

typedef struct {
	uint16_t total;		// every row of the list, shown or not (Notes counts them)
	uint8_t n, sel;		// the rows shown, the selected one among them
	ab_pk_row_t r[AB_PK_ROWS];
} ab_pk_rows_t;

// Notes: "n notes, récentes en haut", a row a note, or "Aucune note"
void ab_notes_draw(const ab_pk_rows_t *m);
// A · canal (card 'A': the title, the list's name, its channels) or B's channel (card 'B': no title)
void ab_picker_draw(const ab_pk_rows_t *m, const char *list, char card);
// Quoi sous A ?: Canal (B), Scan, Rien
void ab_sousa_draw(uint8_t sel);
// Scan · liste: the band, every list, then each list
void ab_scanlist_draw(const ab_pk_rows_t *m);
// Nom du canal: the name typed in card A's look and its cursor, the keypad's letters (list: not shown)
void ab_nom_draw(const char *list, const char *name);
// A qui: "Actuel : ...", then the talkgroups and stations
void ab_aqui_draw(const ab_pk_rows_t *m, const char *current, bool dflt);
