// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Equipe (the team by distance) and Fiche (one player): ab_equipe.c draws them, ab_equipe_screen.c runs them
#pragma once
#include "ab_field.h"

#define AB_EQUIPE_MAX	5	// the rows the screen shows at once

typedef struct {
	char role[8];			// "CHEF", in the tag
	char name[AB_TEXT_MAX];
	bool has_pos;
	char dist[12];			// "120 m"
	char dir[4];			// "NE": N NE E SE S SO O NO
	char cards[3];			// the cards they are heard on: "A", "AB", ""
	char age[12];			// "20 s" since their position
	char state[16];			// "touché", "" (Fiche: "actif" when none)
} ab_mate_row_t;

typedef struct {
	char sub[AB_TEXT_MAX];		// "5 membres, par distance"
	uint8_t n, sel;
	ab_mate_row_t m[AB_EQUIPE_MAX];
} ab_equipe_t;

void ab_equipe_draw(const ab_equipe_t *e);
void ab_fiche_draw(const ab_mate_row_t *m);
int ab_dir_index(const char *dir);	// 0 N .. 7 NO, -1 unknown
