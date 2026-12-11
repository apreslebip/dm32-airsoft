// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The Réglages app and its pages (ab_set.c draws them, ab_<name>_screen.c runs each on the radio): Réglages, Squelch
// général, Energie, Info, Affichage, Touches, Langue, Mode discret
#pragma once
#include "ab_ds.h"

#define AB_REGLAGES_ROWS	7	// Squelch général, Mode discret, Affichage, Energie, Touches, Identité, Langue
#define AB_ENERGIE_ROWS		4	// Off, 1, 2, 3
#define AB_TOUCHES_FNS		9	// the functions a side key can take (KF in the simulator)
#define AB_TOUCHES_SHOWN	4	// the rows shown at once
#define AB_REGLAGES_SHOWN	6
#define AB_AFF_BL		8	// backlight steps: 1 s .. 1 min, Toujours
#define AB_AFF_LUM		5	// brightness steps
#define AB_INFO_MAX		160

// Réglages: the rows' values on the right ("4", "Off", "›", "Français"); the names and hints are the design's
typedef struct {
	uint8_t sel;
	char value[AB_REGLAGES_ROWS][AB_TEXT_MAX];
} ab_reglages_t;
void ab_reglages_draw(const ab_reglages_t *m);

// Squelch général: 0 .. 9
typedef struct {
	uint8_t level;
} ab_squelch_t;
void ab_squelch_draw(const ab_squelch_t *m);

// Energie: the battery (volts, percent), then a row a power-saving level, the one in use marked "actuel"
typedef struct {
	char volts[16];		// "7.9 V", "" unknown
	char pct[AB_TEXT_MAX];	// "72 % · autonomie"
	char note[AB_TEXT_MAX];	// "à mesurer"
	uint8_t fill;		// the battery drawing's fill, percent
	uint8_t sel, cur;
	char name[AB_ENERGIE_ROWS][AB_TEXT_MAX];
	char desc[AB_ENERGIE_ROWS][AB_TEXT_MAX];
} ab_energie_t;
void ab_energie_draw(const ab_energie_t *m);

// Info: a title and a text, '\n' between its lines (each wrapped to the screen)
typedef struct {
	char title[AB_TEXT_MAX];
	char text[AB_INFO_MAX];
} ab_info_t;
void ab_info_draw(const ab_info_t *m);

// Affichage: the section selected (0 theme, 1 backlight, 2 brightness), the theme previewed (0 Dark, 1 Sun, 2 Night,
// 3 Old), the backlight step (0 .. AB_AFF_BL - 1) and the brightness step (0 .. AB_AFF_LUM - 1)
typedef struct {
	uint8_t sel, theme, bl, lum;
} ab_affichage_t;
void ab_affichage_draw(const ab_affichage_t *m);
extern const char *const ab_aff_bl_names[AB_AFF_BL];

// Touches: the key being set (0 SK1, 1 SK2), the function selected and the one the key has (0xFF none of these)
typedef struct {
	uint8_t key, sel, cur;
} ab_touches_t;
void ab_touches_draw(const ab_touches_t *m);
extern const char *const ab_touches_fns[AB_TOUCHES_FNS];

// Langue: 0 Français, 1 English; cur the one in use
typedef struct {
	uint8_t sel, cur;
} ab_langue_t;
void ab_langue_draw(const ab_langue_t *m);

// Mode discret: 0 Normal, 1 Discret selected; disc: discreet mode is on
typedef struct {
	uint8_t sel;
	bool disc;
} ab_discretc_t;
void ab_discretc_draw(const ab_discretc_t *m);

// Opens Info with this title and text (Réglages > Identité)
void ab_info_open(const char *title, const char *text);
