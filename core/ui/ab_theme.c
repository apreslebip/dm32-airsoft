// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// The color themes (ab_theme.h). Dark is the simulator's .scr variables, the others its THP table
#include "ab_theme.h"

#define C(v)	RGB565(((v) >> 16) & 0xFFu, ((v) >> 8) & 0xFFu, (v) & 0xFFu)
#define PAL(bg, sur, ln, tx, sub, dim, blue, bfg, green, amber, red, violet, focus) \
	{ C(bg), C(sur), C(ln), C(tx), C(sub), C(dim), C(blue), C(bfg), C(green), C(amber), C(red), C(violet), C(focus) }

const ab_palette_t ab_palettes[AB_THEMES] = {
	PAL(0x0B0D10, 0x111418, 0x2A2F36, 0xF0F3F6, 0x9AA3AE, 0x5A616B, 0x4DA3FF, 0x08121F, 0x45D6A0, 0xF5C542, 0xE5484D,
	    0xB59CFF, 0x0F1B2A),	// Dark
	PAL(0xEAF6FB, 0xFFFFFF, 0x9FD3E6, 0x07263A, 0x2E5A73, 0x86AFC2, 0x0A7CFF, 0xFFFFFF, 0x009E78, 0xEA6200, 0xF2294E,
	    0x7B3FF2, 0xD3EEF8),	// Sun
	PAL(0x000000, 0x000000, 0x123A33, 0x3E8F7A, 0x2C6A5A, 0x18392F, 0x3E8F7A, 0x000000, 0x3E8F7A, 0x4C8FA6, 0x5AA390,
	    0x2F6E86, 0x0A1F1A),	// Night
	PAL(0xB8C2A0, 0xAEB894, 0x5E6A4E, 0x1B2416, 0x3A4632, 0x76826A, 0x1B2416, 0xB8C2A0, 0x1B2416, 0x1B2416, 0x1B2416,
	    0x1B2416, 0xA4AE8A),	// Old
};

const char *const ab_theme_names[AB_THEMES] = { "Dark", "Sun", "Night", "Old" };

const ab_palette_t *ab_pal = &ab_palettes[0];

void ab_theme_use(uint8_t theme)
{
	ab_pal = &ab_palettes[theme < AB_THEMES ? theme : 0];
}

uint8_t ab_theme_current(void)
{
	return (uint8_t)(ab_pal - ab_palettes);
}
