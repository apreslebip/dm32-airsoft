// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Pieces shared by the field screens (Equipe, Fiche, Scope, Copy, Partage, Envoi, Radio FM, Nouvelle fréq.) that the
// design system's components (ab_ds.h) don't have yet: letter chips inside a line, frequencies with their small
// digits, the summary lines, the .lr rows, progress bars, centered hints, wrapped text, and the shapes the fonts lack
// (◀ ▶, the diagonal arrows, ›)
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "ab_ds.h"

#define ABF_LH14	2150		// line-height 1.2 at 14 px
#define ABF_LH16	2457		// line-height 1.2 at 16 px
#define ABF_LH_HINT	AB_PX(17.5)	// .hint { line-height: 1.25 }

color_t abf_card_color(char card);	// 'B' amber, else blue

// .lt inside a line: a w x w box (1 px border, radius 2) whose top is top, its letter in f centered; filled: the
// card's color behind a dark letter, always now (filled is kept for the callers). ty: the letter's line top below the
// box's (1 px, 2 in a 16 px line box)
void abf_chip(int32_t x, int32_t top, int32_t w, const ab_font_t *f, char c, bool filled, int32_t ty);

// Text whose lone A and B (as the simulator's CHIP) are chips: the line's top and height place them, mr is the chip's
// right margin. Returns the pen after it; abf_rich_w measures it the same way
int32_t abf_rich(const ab_font_t *f, int32_t x, int32_t top, int32_t lh, const char *s, color_t c, bool filled,
		 int32_t mr);
int32_t abf_rich_w(const ab_font_t *f, const char *s, int32_t mr);

// A frequency as the simulator shows it (FQ): on the 6.25 kHz grid, "446.093" and its last digits "75"
void abf_fq(uint32_t hz, char main[12], char sub[4]);
// main then sub small and dim, 1 px after (.fd); returns the pen after it
int32_t abf_freq(const ab_font_t *f, int32_t x, int32_t base, const char *main, const char *sub, color_t c);
int32_t abf_freq_w(const ab_font_t *f, const char *main, const char *sub);

// .sum: lines of "label : value" from y (padding 3px 5px), the values in a column after the widest label; a value
// may end with a frequency's small digits (subs[i], or NULL); a rule under them. Returns its bottom
int32_t abf_sum(int32_t y, int n, const char *const *labels, const char *const *values, const char *const *subs);

// .lr: a row of a choice list, y..y+h; its selection (the context's fill and frame), its rule (not the last); the
// baseline of its 16 px label
int32_t abf_lr(int32_t y, int32_t h, bool sel, ab_ctx_t ctx, bool last);

// .prog: a bar w x 8 at x, y, radius 4, filled to permille of it
void abf_prog(int32_t x, int32_t y, int32_t w, int permille, color_t c);

// Lines of 14 px text, centered on the screen (or from x 5), lh apart from top
void abf_lines(int32_t top, int32_t lh, const char *const *lines, int n, color_t c, bool center);

// s wrapped into lines w wide from x, lh apart from top (draw false: only counts them). Returns the lines
int abf_wrap(const ab_font_t *f, int32_t x, int32_t top, int32_t w, int32_t lh, const char *s, color_t c, bool draw);

// Shapes the fonts lack: a triangle ◀ (left) or ▶ about h high with its box at x, top; an arrow toward one of the
// eight directions (0 N, 1 NE ... 7 NO) centered on cx, cy, about size px long; the › chevron at x in a line
void abf_tri(int32_t x, int32_t top, int32_t h, bool left, color_t c);
void abf_arrow(int32_t cx, int32_t cy, int32_t size, int dir, color_t c);
int32_t abf_chevron(const ab_font_t *f, int32_t x, int32_t base, color_t c);
