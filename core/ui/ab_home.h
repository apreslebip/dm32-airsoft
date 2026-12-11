// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Home as the web simulator draws it (dm32/index.html, home()): the cards A, then B or the scan, then the team, and
// the bar of the two keys. What it shows is a model filled from the radio (ab_home_from_view) or by a test.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "gfx.h"

// The simulator's palette (.scr variables), of the theme in use (ab_theme.h)
#include "ab_theme.h"
#define AB_BG		(ab_pal->bg)
#define AB_SUR		(ab_pal->sur)
#define AB_LN		(ab_pal->ln)
#define AB_TX		(ab_pal->tx)
#define AB_SUB		(ab_pal->sub)
#define AB_DIM		(ab_pal->dim)
#define AB_BLUE		(ab_pal->blue)
#define AB_BFG		(ab_pal->bfg)
#define AB_GREEN	(ab_pal->green)
#define AB_AMBER	(ab_pal->amber)
#define AB_RED		(ab_pal->red)
#define AB_VIOLET	(ab_pal->violet)
#define AB_FOCUS	(ab_pal->focus)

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
	bool amber;			// a private call (.big.am, .to.am): the large line and all of the third in amber
	char freq[12];			// "438.250", the frequency to the kHz
	char freq_sub[4];		// "00": its last digits, small and dim
	char tag2[AB_TEXT_MAX];		// expanded: the tag after the frequency ("POWER MID")
	char line[AB_TEXT_MAX];		// compact: its one line ("HAUTE · 446.006"), freq_sub after it
	uint8_t smeter;			// lit segments of 16
	char msg[AB_TEXT_MAX];		// a message not read yet, in green with an envelope, in place of the tags (expanded)
	uint8_t msg_more;		// or of the line (compact); msg_more: how many others ("+1")
	bool sweep;			// the scan card sweeping: a bar under the line, its violet segment at sweep_pos %
	uint8_t sweep_pos;
	uint8_t gps;			// the position to the command post goes on this card: AB_GPS_* (the mark before state)
} ab_chan_card_t;
enum { AB_GPS_NONE, AB_GPS_FIX, AB_GPS_NOFIX };

typedef struct {
	char name[AB_TEXT_MAX];
	char where[AB_TEXT_MAX];	// "80 m O"
} ab_mate_t;

typedef struct {
	ab_chan_card_t a;
	bool has_b;
	ab_chan_card_t b;
	bool add_slot;			// nothing under A: B's place a dashed card, "≡ OK pour ajouter B ou S" (.card.addw)
	bool has_team;			// the team card; no one with a position: "Aucune position" (team_n 0)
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
// The card's letter (.lt), 16 x 16, filled: x its left, line_top the top of the 14 px line it sits in
void ab_letter(int32_t x, int32_t line_top, char c, color_t col);
// A line holding a letter is a pixel taller than a line of text, the letter's box from its top, the text a pixel lower
#define AB_LT_RISE	AB_PX(1)
color_t ab_card_color(ab_card_kind_t k);

// The bar (BB in the simulator): up to three items, a key in bold and what it does. A right-hand key (EXIT "⌂", P2)
// comes after its words (.rk), the others before; "⌂" is green; card puts that card's letter after the words
typedef struct {
	const char *key, *label;
	char card;
	bool rk;
} ab_bar_item_t;
void ab_bar(const ab_bar_item_t *items, int n);
// pct % of fg over bg, per 8-bit channel (CSS color-mix in srgb)
color_t ab_mix(color_t fg, color_t bg, unsigned pct);
