// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scope (the band, a bar a channel): ab_scope.c draws it, ab_scope_screen.c runs it
#pragma once
#include "ab_field.h"

#define AB_SCOPE_BARS	24

typedef struct {
	char band[8];			// "UHF"
	uint32_t center_hz;
	uint8_t bars[AB_SCOPE_BARS];	// each bar's height, px (0: nothing heard)
	uint8_t mk;			// the cursor's bar
	char left[12], right[12];	// the axis: "PMR 1", "PMR 16"
	char cursor[AB_TEXT_MAX];	// "Curseur · PMR 7"
	uint32_t cursor_hz;
	uint8_t smeter;			// lit squares of 16
} ab_scope_t;

void ab_scope_draw(const ab_scope_t *m);
