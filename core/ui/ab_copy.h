// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Copy (the frequency, then the CTCSS, of a radio that transmits nearby): ab_copy.c draws it, ab_copy_screen.c runs it
#pragma once
#include "ab_field.h"

typedef struct {
	uint8_t step;		// 1 the frequency, 2 the CTCSS, 3 found
	int permille;		// the step's progress
	uint32_t hz;		// steps 2 and 3
	char ctcss[8];		// step 3: "88.5"
} ab_copy_t;

void ab_copy_draw(const ab_copy_t *m);
