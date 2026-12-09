// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Home as the web simulator draws it (dm32/index.html, home()): the cards A, then B or the scan, then the team, and
// the bar of the two keys. What it shows is a model filled from the radio (ab_home_from_view) or by a test.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "gfx.h"

// The simulator's palette (.scr variables)
#define AB_BG		RGB565(0x0B, 0x0D, 0x10)
#define AB_SUR		RGB565(0x11, 0x14, 0x18)
#define AB_LN		RGB565(0x2A, 0x2F, 0x36)
#define AB_TX		RGB565(0xF0, 0xF3, 0xF6)
#define AB_SUB		RGB565(0x9A, 0xA3, 0xAE)
#define AB_DIM		RGB565(0x5A, 0x61, 0x6B)
#define AB_BLUE		RGB565(0x4D, 0xA3, 0xFF)
#define AB_BFG		RGB565(0x08, 0x12, 0x1F)
#define AB_GREEN	RGB565(0x45, 0xD6, 0xA0)
#define AB_AMBER	RGB565(0xF5, 0xC5, 0x42)
#define AB_RED		RGB565(0xE5, 0x48, 0x4D)
#define AB_VIOLET	RGB565(0xB5, 0x9C, 0xFF)

#define AB_TEXT_MAX	32
#define AB_TEAM_MAX	4

typedef enum { AB_CARD_A, AB_CARD_B, AB_CARD_SCAN, AB_CARD_TEAM } ab_card_kind_t;

// A channel card: expanded (the one PTT goes out on) or compact
typedef struct {
	ab_card_kind_t kind;
	bool expanded;
	char list[AB_TEXT_MAX];		// the list's name (header, after the letter)
	char state[AB_TEXT_MAX];	// header, right: "PTT", "ecoute", "RX"
	char big[AB_TEXT_MAX];		// expanded: the large line (destination or channel name)
	char to_em[AB_TEXT_MAX];	// expanded: the third line, its dim start ("Groupe") ...
	char to[AB_TEXT_MAX];		// ... and the rest (" · 8 radios"), or all of it in the text color
	char freq[12];			// "438.250", the frequency to the kHz
	char freq_sub[4];		// "00": its last digits, small and dim
	char tag2[AB_TEXT_MAX];		// expanded: the tag after the frequency ("POWER MID")
	char line[AB_TEXT_MAX];		// compact: its one line ("HAUTE · 446.006"), freq_sub after it
	uint8_t smeter;			// lit segments of 16
	char msg[AB_TEXT_MAX];		// a message not read yet, in green with an envelope, in place of the tags (expanded)
	uint8_t msg_more;		// or of the line (compact); msg_more: how many others ("+1")
	bool sweep;			// the scan card sweeping: a bar under the line, its violet segment at sweep_pos %
	uint8_t sweep_pos;
} ab_chan_card_t;

typedef struct {
	char name[AB_TEXT_MAX];
	char where[AB_TEXT_MAX];	// "80 m O"
} ab_mate_t;

typedef struct {
	ab_chan_card_t a;
	bool has_b;
	ab_chan_card_t b;
	bool has_team;
	char team_note[AB_TEXT_MAX];	// header, right: "3 plus proches"
	uint8_t team_n;
	ab_mate_t team[AB_TEAM_MAX];
	// The bar (BB): a key and what it does on the left, the same on the right; a right key "⌂" (EXIT) is green
	char bar_left_key[4];		// "P1"
	char bar_left[AB_TEXT_MAX];	// "Réglages"
	char bar_left_card;		// the card letter after it, or 0
	char bar_right_key[8];		// "P2", "⌂"
	char bar_right[AB_TEXT_MAX];	// "Menu", "Marquer lu"
} ab_home_t;

void ab_home_draw(const ab_home_t *m);

// Shared with the other screens drawn the simulator's way (ab_call.c)
#include "ab_text.h"
typedef struct {
	int32_t h, base;	// a line box's height and where its baseline sits in it, 1/128 px
} line_t;
void lb_above_below(const ab_font_t *f, int32_t lh, int32_t *above, int32_t *below);
line_t line_box(const ab_font_t *f, int32_t lh, const ab_font_t *f2, int32_t lh2);
void ab_letter(int32_t x, int32_t line_top, int32_t w, int32_t lh, char c, color_t col, bool filled);
color_t ab_card_color(ab_card_kind_t k);

// The bar (BB in the simulator): up to three items, a key in bold and what it does. A right-hand key (EXIT "⌂", P2)
// comes after its words (.rk), the others before; "⌂" is green; card puts that card's letter after the words
typedef struct {
	const char *key, *label;
	char card;
	bool rk;
} ab_bar_item_t;
void ab_bar(const ab_bar_item_t *items, int n);
