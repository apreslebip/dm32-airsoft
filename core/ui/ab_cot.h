// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The position to the command post as a Cursor on Target event (CoT 2.0 XML, as ATAK reads it): the radio's DMR ID as
// its uid, its name as the callsign, its role as ATAK's team role, the position with its error. Pure: the caller
// gives the time (UTC from the GPS) and sends the text (ab_cmd_screen.c, one UDP datagram to AB_COT_PORT)
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define AB_COT_PORT	17400	// the UDP port the command post's ATAK plugin listens on
#define AB_COT_STALE_S	600	// the event goes stale after this: a few missed sends

typedef struct {
	uint32_t id;		// DMR ID
	const char *callsign;	// the radio's name ("" : "ID <id>")
	const char *role;	// ATAK's role: "Medic"
	int32_t lat, lon;	// 1e-7 degree
	uint32_t err_m;		// circular error, meters
	uint32_t date;		// ddmmyy (UTC)
	uint32_t hms;		// hhmmss (UTC)
} ab_cot_t;

// The event into out (NUL-terminated); its length, 0 when it doesn't fit or the time is not a time
size_t ab_cot_build(char *out, size_t n, const ab_cot_t *c);
// Another radio's event as ab_cot_build makes it (n bytes, not NUL-terminated): the ATAK role it carries into role
// (NUL-terminated, cut to fit); false when it is not such an event or has no role
bool ab_cot_role(const uint8_t *ev, size_t n, char *role, size_t cap);
