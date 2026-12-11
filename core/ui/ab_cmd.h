// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The position app and the identity (ab_cmd.c draws them, ab_cmd_screen.c runs them): Position au commandement
// (cmd), La position part par (cmdc), Identité (identite)
#pragma once
#include "ab_ds.h"
#include "ab_ident.h"

// The state in the header: off (grey, no mark), sent (green), no GPS fix (amber), on but it can't go (amber: when
// says why)
enum { AB_CMD_OFF, AB_CMD_SENT, AB_CMD_NOFIX, AB_CMD_NOSEND };

typedef struct {
	uint8_t sel;			// 0 Partager, 1 Envoyer par, 2 Rythme
	uint8_t state;			// AB_CMD_*
	char when[AB_TEXT_MAX];		// sent: "il y a 40 s · ±4 m"; NOSEND: why
	bool on;
	char card;			// 'A' / 'B'
	char chan[AB_TEXT_MAX];		// that card's channel: "GOLF"
	uint8_t rate;			// AB_RATE_*
} ab_cmd_t;
void ab_cmd_draw(const ab_cmd_t *m);

typedef struct {
	char list[AB_TEXT_MAX];		// the card's list
	char name[AB_TEXT_MAX];		// its channel
	char to[AB_TEXT_MAX];		// DMR: after "Public" (" sur GOLF"), or "Privé" (" avec HULKY")
	bool priv;			// DMR: a private call
	uint32_t hz;
	bool dmr;			// FM: no data, the card greyed
	bool has_to;			// DMR: a talkgroup or station to send to
} ab_cmdc_card_t;

typedef struct {
	uint8_t sel;			// 0 A, 1 B
	char cur;			// the card the position goes on now
	ab_cmdc_card_t c[2];
} ab_cmdc_t;
void ab_cmdc_draw(const ab_cmdc_t *m);

#define AB_IDENT_NAME	0xFFu		// ab_identite_t.sel: the name selected, not a role

typedef struct {
	char id[AB_TEXT_MAX];		// "ID 2080001"
	char name[AB_TEXT_MAX];		// the radio's name
	uint8_t role, sel;		// the role kept, the one selected on the grid (AB_IDENT_NAME: the name)
} ab_identite_t;
void ab_identite_draw(const ab_identite_t *m);
// Nom (Identité's name typed, the simulator's nom for nmFor 'me'): the name in the card framed green, the cursor after it
void ab_idnom_draw(const char *name);
