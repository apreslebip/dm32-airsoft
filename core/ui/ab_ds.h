// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The design system's components (dm32/index.html, « Règles d'écran »), shared by every screen drawn the simulator's
// way: the title bar, the selection frame, the toast. The bar of the keys and the card's letter are in ab_home.h
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "ab_home.h"

// The selection's fill and frame for a context (.sel / .gsel / .bsel): the context's color mixed into the background
// (A 7 %, B 8 %, scan 11 %, apps 7 %) and its frame at 97 / 69 / 89 / 87 %
typedef enum { AB_CTX_A, AB_CTX_B, AB_CTX_SCAN, AB_CTX_APPS } ab_ctx_t;
color_t ab_sel_fill(ab_ctx_t c);
color_t ab_sel_frame(ab_ctx_t c);

// .sb: the title bar, 24 px, radius 3, the text's color at 7 % over the background, its title in capitals without
// accents, in --sub (the caller gives it so)
void ab_title(const char *title);

// The toast (.tov .hud): the screen veiled, a 140 px square centered, a ✓ (or ✕ for a refusal, red) in the context's
// color, a title and a line under it. Drawn over whatever the screen drew
void ab_toast(const char *title, const char *line, ab_ctx_t ctx, bool refused);

// A toast from one text: "Title · line" or "Title : line", a refusal ("Pas de ...") red
void ab_toast_text(const char *text, ab_ctx_t ctx);

// .sub2: the line under a title, 22 px with a rule under it, its words in --sub from the left (and the card's letter
// after them, outlined), others against the right edge
void ab_sub(int32_t y, const char *left, char card, const char *right);

// The rows of a list filling y0..y1 (.scr>.row: equal shares, at least min_h, at most 72 px): their tops and heights
void ab_rows(int n, int32_t y0, int32_t y1, int32_t min_h, int32_t *top, int32_t *h);
// .row: its name 16 px bold on the left, a value 14 px on the right (--sub, the text color when selected), a rule
// under it (not the last); selected: the context's fill and a 1 px frame inside
void ab_row(int32_t y, int32_t h, const char *label, const char *right, bool sel, ab_ctx_t ctx, bool last);

void ab_apps_draw(uint8_t focus);

// Screen ids of the screens drawn the simulator's way (ui_nav.h SCR_AB_*) are pushed with ui_push like any other
