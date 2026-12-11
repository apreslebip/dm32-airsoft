// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Home's model from the radio (ab_home_radio.c)
#pragma once
#include "ab_call.h"
#include "ab_home.h"
#include "ui_screens.h"
#include "ui_svc.h"

void ab_home_from_view(const radio_view_t *v, const ui_state_t *s, ab_home_t *m);
// The transmit or receive screen for the view: false when neither is up (idle, an FM reception, a refused PTT)
bool ab_call_from_view(const radio_view_t *v, const ui_state_t *s, ab_call_t *c);
// The scan is stopped on a signal (Home offers to note it)
bool ab_scan_hit(const radio_view_t *v, const ui_state_t *s);
// PTT on the scan's card (the simulator's S.ptt 'w' with the scan under A: ▼ Prendre on a hit, ▲▼ while it runs):
// the scan's card large, A small. Off whenever the scan isn't running
bool ab_scan_ptt(const ui_state_t *s);
void ab_scan_ptt_set(bool on);
// What Scan · liste chose, for the scan card while the scan runs: its title ("Bande", "Toutes", a list) and its
// sub-line ("VHF + UHF", "n canaux"). Forgotten when the scan stops
void ab_scan_label_set(const char *name, const char *to);
// The scanned list's name (the simulator's SNAME): what Scan · liste chose, else the radio's zone
const char *ab_scan_name(const radio_view_t *v);
// The widget's sound (* on Home): B's calls, or the scan's, silent while PTT is on A
bool ab_widget_muted(void);
void ab_widget_mute_set(bool muted);
void ab_widget_tick(const radio_view_t *v, const ui_state_t *s);	// every view: the speaker as the mute wants it
// A DMR call heard on A, on the receive screen (SK1 calls the caller alone)
bool ab_rx_on_a(const radio_view_t *v, const ui_state_t *s);
// A DMR channel out of the mission (noted or typed in, Nouvelle fréq.): no talkgroup of its own. Home shows its name
// and "CC 3 · INT 1" where the mission's show who PTT talks to
bool ab_off_mission(const radio_view_t *v);
// A private call chosen for now on the channel (Home's Back: back to the group)
bool ab_priv_now(const radio_view_t *v);
// Every view, the UI's tick: true when a private call just went back to the group, 20 s after its last exchange
// (Home then says "Retour au groupe")
bool ab_priv_tick(const radio_view_t *v, uint32_t now_ms);
// The card a received message came in on, 'A' or 'B' (the Texte app notes it when it arrives; weak default 'A')
char ab_msg_card_of(const ui_msg_t *msg);


