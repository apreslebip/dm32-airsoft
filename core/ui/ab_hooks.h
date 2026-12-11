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
// PTT pressed (from ab_key_first): the card's start sound when its Son PTT is on (ab_tiles_screen.c)
void ab_ptt_sound(const input_event_t *ev);
// Discreet mode on top (ab_discret_screen.c), any key before ab_key_first: while dark, lights the screen for a few
// seconds and takes the key (true); PTT, the radio's live keys and Back held are left alone. ab_discret_tick, every UI
// tick: dark again
bool ab_discret_wake(const input_event_t *ev);
bool ab_discret_on(void);	// the discreet mode is on (its screen under another one included)
bool ab_discret_up(void);	// the discreet screen is on top: a key on a dark backlight still reaches it
void ab_discret_tick(uint32_t now_ms);
// Home is drawn: whatever our screens changed for the moment goes back (backlight, beeps, A, PTT)
void ab_home_reached(void);
// The key map the input task gets (n entries, built from the board's and the key assignment): SK1 and SK2 as Touches
// set them (ab_keys.h), over whatever the codeplug's quick-key slots gave them (ab_keys_screen.c)
void ab_keys_map(keymap_entry_t *map, uint8_t n);

// Power-up: B's channel picker forgets the B it opened on (ab_picker_screen.c)
void ab_picker_init(void);
// The app Apps has focused (ab_apps_screen.c), set by ui_go_apps
void ab_apps_focus(uint8_t i);

#endif
