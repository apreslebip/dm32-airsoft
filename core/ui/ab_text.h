// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Text as the web simulator's browser draws it: glyphs taken from Chrome (tools/apreslebip_glyphs.py), placed at
// sub-pixel positions, 16 levels of coverage blended over what is already drawn. Lengths are in 1/128 px: Chrome's
// layout unit is 1/64, and its flex layout hands out halves of it, so a layout computed the CSS way lands where the
// browser puts it.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include "gfx.h"

#define AB_PX(n)	((int32_t)((n) * 128))	// whole or decimal pixels to 1/128 px (constants only)
#define AB_U(v)		((int32_t)(v) * 2)		// a font's 1/64 px metric in 1/128 px

typedef struct {
	uint32_t off;		// first byte in the font's bits
	int8_t x, y;		// the inked box's left and top, relative to the pen's pixel and the baseline's row
	uint8_t w, h;		// 0 x 0: nothing to draw (a space)
} ab_glyph_t;

typedef struct {
	uint16_t size;		// CSS px, 1/64
	uint32_t adv;		// advance, 1/4096 px: Chrome adds the advances as floats, 1/64 px would drift
	uint16_t asc, desc;	// ascent and descent, 1/64 px: the content box is asc + desc high
	uint8_t phases;		// sub-pixel positions the glyphs were drawn at (1: a whole-pixel advance)
	const ab_glyph_t *glyphs;	// phases x the characters of ab_font_cps
	const uint8_t *bits;	// 4-bit coverage rows, high nibble left
} ab_font_t;

extern const uint16_t ab_font_cps[], ab_font_ncp;

typedef struct {
	color_t fg;
	uint8_t lut[16];
} ab_tone_t;
extern const ab_tone_t ab_tones[];
extern const uint8_t ab_ntones;
// The design system's three text styles (dm32/index.html, « Règles d'écran »): 14 px, 16 px bold, 40 px bold; and three
// fonts of a few glyphs: the card's letter in a choice (22 px bold), the bar's icons scaled 1.2 and its star 1.5
extern const ab_font_t ab_font_r14, ab_font_b16, ab_font_b40, ab_font_b22, ab_font_r17, ab_font_r21;

// The baseline of a line box (top, line height) as CSS puts it, 1/128 px, and the one Chrome paints text on
int32_t ab_baseline_raw(const ab_font_t *f, int32_t top, int32_t lh);
int32_t ab_baseline(const ab_font_t *f, int32_t top, int32_t lh);
// The same for a line whose baseline sits above px below its top (a line box of several fonts, line_box())
int32_t ab_baseline_at(int32_t top, int32_t above);
// Text s is UTF-8 (our sources) or the radio's one-byte text (tools/i18n.py: the French catalog, codeplug names and
// received messages are Latin-1, with font.h's glyph bytes and text alternates, drawn in their first form); a
// character the fonts lack is drawn without its accent, else as '?'
// s as UTF-8 into out (cap bytes with the terminator, cut at a whole character), returns its length
size_t ab_text_utf8(const char *s, char *out, size_t cap);
// Width of s with letter spacing ls (1/128 px each character), 1/128 px
int32_t ab_text_width(const ab_font_t *f, const char *s, int32_t ls);
// Draws s with its pen at x and its baseline at base (1/128 px), returns the pen after it
int32_t ab_text(const ab_font_t *f, int32_t x, int32_t base, const char *s, color_t fg, int32_t ls);
// The same cut with an ellipsis where it would pass right (CSS text-overflow: ellipsis)
int32_t ab_text_fit(const ab_font_t *f, int32_t x, int32_t base, const char *s, color_t fg, int32_t ls, int32_t right);
// overflow: hidden on a box: nothing drawn outside it until gfx_clip_off()
void ab_clip(int32_t x, int32_t y, int32_t w, int32_t h);
// One line box: s at x in a box from top, lh high
static inline int32_t ab_text_box(const ab_font_t *f, int32_t x, int32_t top, int32_t lh, const char *s, color_t fg,
				  int32_t ls)
{
	return ab_text(f, x, ab_baseline(f, top, lh), s, fg, ls);
}

// Boxes as Chrome paints them: edges snapped to the nearest whole pixel where they are on the screen
// Half of extra (1/128 px) as Chrome centers a box in it: to its nearest layout unit (1/64 px), halves up. Every
// centering goes through it: a half truncated instead lands a box or a line a pixel off
int32_t ab_center(int32_t extra);
void ab_fill(int32_t x, int32_t y, int32_t w, int32_t h, color_t c);
// A filled rounded box with a border (bw px, 0 none) and corner radius r px: CSS border-radius on a small box
void ab_box(int32_t x, int32_t y, int32_t w, int32_t h, int r, int bw, color_t border, color_t fill, bool filled);
// The same with only some corners rounded (border-radius: 3px 3px 0 0)
#define AB_TL		1u
#define AB_TR		2u
#define AB_BL		4u
#define AB_BR		8u
#define AB_CORNERS	15u
void ab_box_c(int32_t x, int32_t y, int32_t w, int32_t h, int r, int bw, color_t border, color_t fill, bool filled,
	      uint8_t corners);
