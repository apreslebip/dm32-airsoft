// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// Where the radio's UI (ui_app.c) hands over to Après le bip's screens (CONFIG_AB_UI). Each has a weak default in
// ab_stubs.c that does nothing; the module that needs it gives the strong definition.
#ifndef AB_HOOKS_H
#define AB_HOOKS_H

#include <stdbool.h>
#include <stdint.h>
#include "input/input.h"
#include "radio/radio.h"

// Every new radio view, whatever the screen: keep what our screens remember (the team heard on the air, ...)
void ab_view_tick(const radio_view_t *v, uint32_t now_ms);
// PTT on one of our screens: true when that screen takes PTT itself (send a message, a list). The screen has kept PTT
// from the radio with ui_svc_ptt_block(true) and gets ACT_PTT's DOWN and UP in its key handler
bool ab_ptt_wanted(void);
// Any key before the screen sees it, after the key lock: true when one of our functions took it (a side key set to
// Discret, Noter, ...)
bool ab_key_first(const input_event_t *ev);
// Home is drawn: whatever our screens changed for the moment goes back (backlight, beeps, A, PTT)
void ab_home_reached(void);

#endif
