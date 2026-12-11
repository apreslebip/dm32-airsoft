// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The radio's identity as the others see it (CONFIG_AB_UI): its role (ATAK's roles, ROLES in the simulator), and the
// position sent to the command post (Position app: on or off, the card it goes on, its rhythm). Kept in one pref
// byte (ab_store.h AB_PREF_IDENT). Also the shapes these screens draw that the fonts lack: the GPS mark, the
// direction arrow, both antialiased as the browser draws its SVG
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "ab_ds.h"

#define AB_ROLES	8

typedef struct {
	const char *tag;	// "MED": the tag in lists and on the grid
	const char *name;	// "Médic"
	const char *brief;	// "Médic": the name in a list's second line ("Chef" for Chef de groupe)
	const char *atak;	// ATAK's role, sent with the position: "Medic"
} ab_role_t;
extern const ab_role_t ab_roles[AB_ROLES];
// The role whose tag is tag, -1 none
int ab_role_find(const char *tag);
// The role whose ATAK name is atak (as a position event carries it), -1 none
int ab_role_atak(const char *atak);

// The position's rhythm: every 1, 2 or 5 minutes and after 15 m moved, or at PTT only
enum { AB_RATE_1MIN, AB_RATE_2MIN, AB_RATE_5MIN, AB_RATE_PTT, AB_RATES };
extern const char *const ab_rate_names[AB_RATES];

uint8_t ab_ident_role(void);
void ab_ident_set_role(uint8_t r);
bool ab_pos_on(void);
void ab_pos_set_on(bool on);
char ab_pos_card(void);			// 'A' or 'B'
void ab_pos_set_card(char c);
uint8_t ab_pos_rate(void);		// AB_RATE_*
void ab_pos_set_rate(uint8_t r);

// The GPS mark (GPSK): a ring, a dot and four ticks in a size x size box at x, top (1/128 px)
void ab_gps_mark(int32_t x, int32_t top, int32_t size, color_t c);
// The arrow of the Fiche (36 px): the simulator's AROUT, its shaft stopping before the tip, turned toward one of the
// eight directions (0 N, 1 NE ... 7 NO) in a size x size box at x, top
void ab_dir_arrow(int32_t x, int32_t top, int32_t size, int dir, color_t c);
// a/16 of fg over what is drawn at x, y
void ab_px_blend(int x, int y, color_t fg, unsigned a16);
// fg at a/16 over bg
color_t ab_mix16(color_t fg, color_t bg, unsigned a16);
