// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// The color themes of Après le bip's screens, as the simulator has them (dm32/index.html, THP and the .scr
// variables): Dark (the default), Sun, Night, Old. The AB_* colors of ab_home.h read the theme in use
#pragma once
#include <stdint.h>
#include "gfx.h"

#define AB_THEMES	4

// The simulator's 13 screen variables (--bg, --sur, ...)
typedef struct {
	color_t bg, sur, ln, tx, sub, dim, blue, bfg, green, amber, red, violet, focus;
} ab_palette_t;

extern const ab_palette_t ab_palettes[AB_THEMES];
extern const char *const ab_theme_names[AB_THEMES];	// "Dark", "Sun", "Night", "Old"
// The theme in use: every screen draws with it from the next redraw
extern const ab_palette_t *ab_pal;
void ab_theme_use(uint8_t theme);
uint8_t ab_theme_current(void);
