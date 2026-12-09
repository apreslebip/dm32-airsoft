// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Radio FM (broadcast FM on a dial): ab_fm.c draws it, ab_fm_screen.c runs it
#pragma once
#include "ab_field.h"

typedef struct {
	char sub_l[AB_TEXT_MAX];	// "ROCK · stéréo"
	char sub_r[12];			// "4 / 8"
	char freq[8];			// "98.5"
	char prev[8], next[8];		// the stations either side, under the dial
} ab_fm_t;

void ab_fm_draw(const ab_fm_t *m);
void ab_fm_leave(void);	// gives A back what it had before the FM radio; nothing if it is not on
