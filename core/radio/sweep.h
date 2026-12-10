// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// Receiver sweeps (CONFIG_SWEEP; docs/spec/radio-features.md 2.3): what to tune next and what was read. No hardware
// here: the radio core (radio_sm.c) tunes the channel receiver, reads it and passes the readings in.
//
// LEVEL steps the receiver over count frequencies from start by step, over and over, keeping each step's signal
// strength. TONE stays on one frequency and tries the CTCSS tones one by one while a carrier is heard, until the
// receiver's detector matches one (or none of them did). Both end alone when nobody renews them for SWEEP_KEEP_MS:
// the screen that asked for them has gone.
#ifndef RADIO_SWEEP_H
#define RADIO_SWEEP_H

#include <stdint.h>
#include <stdbool.h>
#include "radio/radio.h"

typedef enum { SWEEP_OFF, SWEEP_LEVEL, SWEEP_TONE } sweep_kind_t;
typedef enum { SWEEP_STAY, SWEEP_RETUNE, SWEEP_END } sweep_act_t;

#define SWEEP_SETTLE_MS		50	// readings right after a retune belong to the last step (scan.h SCAN_SETTLE_MS)
#define SWEEP_KEEP_MS		3000	// a sweep nobody renewed for this long ends
#define SWEEP_TONE_CARRIER_MS	350	// a carrier heard this long on one tone without a match: the next tone. CTCSS
					// detection takes 100 to 250 ms (radio-features.md 2)
#define SWEEP_TONE_MATCHES	2	// polls in a row with the tone matched: found

typedef struct {
	uint8_t kind;		// sweep_kind_t
	uint32_t start_hz, step_hz;
	uint8_t count;		// LEVEL: steps
	uint8_t at;		// LEVEL: the step being read; TONE: the tone tried (tones_ctcss index)
	uint32_t tuned_ms;	// when the current step or tone was tuned
	uint32_t kept_ms;	// the last request for this sweep
	uint32_t last_ms;	// the last poll
	uint16_t passes;	// LEVEL: passes over the window completed
	int8_t dbm[RADIO_SWEEP_MAX];	// LEVEL: each step's last reading, RADIO_SWEEP_NONE before it is read
	uint32_t carrier_ms;	// TONE: carrier time heard on this tone past the settle
	uint8_t matches;	// TONE: polls in a row with the tone matched
	bool carrier;		// TONE: a carrier at the last poll
	bool done;		// TONE: over (found_dhz the tone, 0 none of them)
	uint16_t found_dhz;
} sweep_t;

// Start a level sweep, or renew one already running with the same window (its readings stay). count is capped to
// RADIO_SWEEP_MAX; false (nothing started) for an empty window
bool sweep_level(sweep_t *s, uint32_t start_hz, uint32_t step_hz, uint8_t count, uint32_t now_ms);
// Start a tone search on hz, or renew the one running there (a finished one is renewed too: its result stays)
bool sweep_tone(sweep_t *s, uint32_t hz, uint32_t now_ms);
void sweep_end(sweep_t *s);
static inline bool sweep_on(const sweep_t *s) { return s->kind != SWEEP_OFF; }

// Every poll while on: the readings of the receiver as tuned for this step (dbm, carrier: the squelch's carrier test,
// tone_ok: the CTCSS detector matches). RETUNE: tune sweep_hz() / sweep_tone_dhz() now; END: the sweep is over (time
// out, or the tone search finished), give the receiver back
sweep_act_t sweep_poll(sweep_t *s, uint32_t now_ms, int16_t dbm, bool carrier, bool tone_ok);
// Where the receiver should be now
uint32_t sweep_hz(const sweep_t *s);
// TONE: the CTCSS tone to listen with now (Hz x 10); 0 in a level sweep
uint16_t sweep_tone_dhz(const sweep_t *s);
// A reading as kept: dBm clamped into int8_t, never RADIO_SWEEP_NONE
int8_t sweep_clamp(int16_t dbm);
// The view's copy (radio_sweep_view_t): kind, window, readings and the tone search
void sweep_view(const sweep_t *s, radio_sweep_view_t *v);

#endif
