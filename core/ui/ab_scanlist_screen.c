// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scan · liste on the radio: the band, every list, then the codeplug's zones with their channel counts. OK scans the
// row beside A (ui_svc_scan_src: A keeps its channel and PTT, the radio comes back on it when the scan stops; the dual
// watch stops first), then returns Home saying "Scan · <name>". The VFO has only its band. Up / Down or the knob move
// (the rows scroll past five), Back returns
#include <stdio.h>
#include <string.h>
#include "ab_home_radio.h"
#include "ab_pickers.h"
#include "codeplug/codeplug.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define SHOWN	5

static uint16_t sel;

static uint32_t total_channels(void)
{
	static zone_t z;
	uint32_t total = 0;
	for (uint16_t i = 0; i < codeplug_zone_count(); i++)
		if (codeplug_zone(i, &z))
			total += z.count;
	return total;
}

static uint16_t rows(void)
{
	return (uint16_t)(2u + codeplug_zone_count());
}

static void draw(void)
{
	static ab_pk_rows_t m;
	static zone_t z;
	memset(&m, 0, sizeof m);
	uint16_t n = rows(), first = sel >= SHOWN ? (uint16_t)(sel - SHOWN + 1u) : 0u;
	uint32_t total = total_channels();
	for (uint16_t r = first; r < n && m.n < SHOWN; r++) {
		ab_pk_row_t *row = &m.r[m.n];
		if (r == sel)
			m.sel = m.n;
		m.n++;
		if (r == 0) {
			snprintf(row->name, sizeof row->name, "Toute la bande");
			snprintf(row->right, sizeof row->right, "VHF+UHF");
		} else if (r == 1) {
			snprintf(row->name, sizeof row->name, "Toutes");
			snprintf(row->right, sizeof row->right, "%lu canaux", (unsigned long)total);
		} else if (codeplug_zone((uint16_t)(r - 2u), &z)) {
			snprintf(row->name, sizeof row->name, "%s", z.name);
			snprintf(row->right, sizeof row->right, "%u canaux", (unsigned)z.count);
		}
	}
	m.total = n;
	ab_scanlist_draw(&m);
}

static void enter(void)
{
	sel = (uint16_t)(2u + ui_view()->zone_index);
	if (sel >= rows())
		sel = 0;
}

// Row r: 0 the band, 1 every list, then zone r - 2
static void scan_row(uint16_t r)
{
	static zone_t z;
	static char name[CODEPLUG_NAME_LEN + 1], to[16];
	const radio_view_t *v = ui_view();
	uint8_t src = r == 0 ? UI_SCAN_BAND : r == 1 ? UI_SCAN_ALL : UI_SCAN_ZONE;
	uint16_t zi = r >= 2 ? (uint16_t)(r - 2u) : 0u;
	if (src == UI_SCAN_ZONE && (!codeplug_zone(zi, &z) || z.count == 0)) {
		ui_toast("Liste vide");
		return;
	}
	if (src != UI_SCAN_BAND && v->vfo) {
		ui_toast("En VFO : bande seule");
		return;
	}
	if (src == UI_SCAN_BAND) {
		snprintf(name, sizeof name, "Bande");
		snprintf(to, sizeof to, "VHF + UHF");
	} else if (src == UI_SCAN_ALL) {
		snprintf(name, sizeof name, "Toutes");
		snprintf(to, sizeof to, "%lu canaux", (unsigned long)total_channels());
	} else {
		snprintf(name, sizeof name, "%s", z.name);
		snprintf(to, sizeof to, "%u canaux", (unsigned)z.count);
	}
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on)
		ui_dual_stop();
#endif
	bool keep = ab_scan_ptt(&ui_st);	// from Home's P1 (Liste) with PTT on the scan: it stays there
	if (!ui_svc_scan_src(src, zi)) {
		ui_toast("Scan indisponible");
		return;
	}
	ui_st.scanning = true;
	ab_scan_ptt_set(keep);		// after the start, which clears the radio's own
	ab_scan_label_set(name, to);
	static char msg[48];
	snprintf(msg, sizeof msg, "Scan · %s", name);
	ui_go_home();
	ui_toast(msg);
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	uint16_t n = rows();
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			sel = (uint16_t)((sel + (ev->action == ACT_NAV_DOWN ? 1u : n - 1u)) % n);
		return true;
	case ACT_ENC_STEP:
		sel = (uint16_t)((sel + (ev->value > 0 ? 1u : n - 1u)) % n);
		return true;
	case ACT_SELECT:
		if (ev->gesture != GESTURE_PRESS)
			return true;
		scan_row(sel);
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_scanlist_screen = {
	.name = "ab-scanlist", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
