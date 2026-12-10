// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Partage (a list sent by radio: what, to whom, confirm) and Envoi (sending): ab_partage.c draws them,
// ab_partage_screen.c runs them
#pragma once
#include "ab_field.h"

#define AB_PARTAGE_MAX	5	// the rows the screen shows at once

typedef struct {
	uint8_t n, sel;
	char name[AB_PARTAGE_MAX][AB_TEXT_MAX];
	char count[AB_PARTAGE_MAX][16];		// "6 canaux"
} ab_partage_t;

void ab_partage_draw(const ab_partage_t *m);
// A channel as A qui ? shows it in its card: the list, the channel, its frequency, its mode ("DMR", "FM"); name
// empty: no channel there (B without the dual watch)
typedef struct {
	char list[AB_TEXT_MAX];
	char name[AB_TEXT_MAX];
	uint32_t hz;
	char mode[8];
} ab_partage_ch_t;

// A qui ?: what goes, then three cards (A, B, the two), sel the one selected
void ab_partage2_draw(const char *quoi, const ab_partage_ch_t *a, const ab_partage_ch_t *b, uint8_t sel);
// The summary and the key that sends (key: "PTT" as the simulator, "OK" where the radio keeps PTT for the voice)
void ab_partage3_draw(const char *quoi, const char *qui, const char *key);
// Sending: what, to whom, how far, and the line under the bar ("2 / 3")
void ab_envoi_draw(const char *quoi, const char *qui, int permille, const char *hint);
