// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Listes: which list (zone) the card uses (ab_listes.c draws it, ab_listes_screen.c runs it on the radio)
#pragma once
#include "ab_ds.h"

#define AB_LISTES_MAX	5	// the rows the screen shows at once

typedef struct {
	char card;
	uint8_t n, sel;
	char name[AB_LISTES_MAX][AB_TEXT_MAX];
	char count[AB_LISTES_MAX][8];
} ab_listes_t;

void ab_listes_draw(const ab_listes_t *m);
