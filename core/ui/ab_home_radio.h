// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Home's model from the radio (ab_home_radio.c)
#pragma once
#include "ab_call.h"
#include "ab_home.h"
#include "ui_screens.h"

void ab_home_from_view(const radio_view_t *v, const ui_state_t *s, ab_home_t *m);
// The transmit or receive screen for the view: false when neither is up (idle, an FM reception, a refused PTT)
bool ab_call_from_view(const radio_view_t *v, const ui_state_t *s, ab_call_t *c);// The scan is stopped on a signal (Home offers to note it)
bool ab_scan_hit(const radio_view_t *v, const ui_state_t *s);


