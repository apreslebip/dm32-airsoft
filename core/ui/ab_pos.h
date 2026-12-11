// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The position sent to the command post, on the radio (ab_cmd_screen.c)
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "radio/radio.h"

// Every view: sends the position when it is due (CONFIG_AB_POSITION; ab_view_tick calls it)
void ab_pos_tick(const radio_view_t *v, uint32_t now_ms);
// Home's GPS mark for a card ('A' / 'B'): AB_GPS_NONE (not sent there), _FIX, _NOFIX (no fix, or it can't go: see
// ab_pos_can_send)
uint8_t ab_pos_home_mark(char card);
// The position can go now, a fix aside: sending on, the card chosen on a DMR channel with a talkgroup or station, a
// build that sends (CONFIG_AB_POSITION). The card chosen needn't be the one PTT is on: PTT is taken there for the send
// and given back (ab_pos_borrowing)
bool ab_pos_can_send(void);
// PTT is on the position's card for its send, not where the user left it
bool ab_pos_borrowing(void);

// The decisions of ab_pos_tick, pure (the host tests drive them). A view's TX seen: the end of the user's own
// transmission (not the radio's, tx_auto: our own datagram among them) makes the rhythm Au PTT due
void ab_pos_see_tx(bool tx, bool tx_auto);
// Due now at rhythm rate (AB_RATE_*), fix: a position lat, lon (1e-7 degree) known. Every period, or once 15 m from
// the last one sent and 30 s after it; Au PTT after a transmission of the user's. Not before 10 s after the last try
bool ab_pos_due(uint8_t rate, uint32_t now_ms, bool fix, int32_t lat, int32_t lon);
// A datagram handed over at now_ms, from lat, lon (the exact position, the reference for the 15 m)
void ab_pos_asked(uint32_t now_ms, int32_t lat, int32_t lon);
// Its end: on air (ok) or not
void ab_pos_done(bool ok, uint32_t now_ms);
// Forget everything sent (the host tests)
void ab_pos_reset(void);
