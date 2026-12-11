// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Who DMR voice goes to (A qui, ab_aqui_screen.c): the list the screen shows, which Home's knob also steps through
#pragma once
#include <stdbool.h>

// Home's knob on a DMR channel: the next (dir > 0) or previous target of A qui's list after the one in force, taken
// as the A qui screen's OK takes it (until the channel changes; the channel's own contact goes back to its default).
// No toast: Home's large name shows it. False when the list has fewer than two targets (an FM channel: none)
bool ab_aqui_step(int dir);
// PTT on A qui: the row selected stays the target after the transmission, as OK would keep it (no toast). Called
// once a transmission of the user's starts on A qui (ab_view_tick)
void ab_aqui_keep(void);
