// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Scan · liste on the radio: the band, every list, then the codeplug's zones with their channel counts. OK on a zone
// goes to it and scans it (the dual watch stops), then returns Home; the band and every list are not on the radio
// yet. Up / Down or the knob move (the rows scroll past five), Back returns
#include <stdio.h>
#include <string.h>
#include "ab_pickers.h"
#include "codeplug/codeplug.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define SHOWN	5

static uint16_t sel;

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
	uint32_t total = 0;
	for (uint16_t i = 0; i < codeplug_zone_count(); i++)
		if (codeplug_zone(i, &z))
			total += z.count;
	for (uint16_t r = first; r < n && m.n < SHOWN; r++) {
		ab_pk_row_t *row = &m.r[m.n];
		if (r == sel)
			m.sel = m.n;
		m.n++;
		if (r == 0) {
			snprintf(row->name, sizeof row->name, "Toute la bande");
			snprintf(row->right, sizeof row->right, "VHF + UHF");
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

static void scan_zone(uint16_t zi)
{
	static zone_t z;
	const radio_view_t *v = ui_view();
	if (v->vfo || !codeplug_zone(zi, &z)) {
		ui_toast("Pas encore sur la radio");
		return;
	}
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on)
		ui_dual_stop();
#endif
	if (zi != v->zone_index) {
		radio_req_zone(zi);	// a zone change stops a running scan
		ui_st.scanning = false;
	}
	if (!ui_st.scanning) {
		if (!ui_svc_scan(true)) {
			ui_toast("Pas encore sur la radio");
			return;
		}
		ui_st.scanning = true;
	}
	static char msg[48];
	snprintf(msg, sizeof msg, "Scan · %s", z.name);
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
		if (sel < 2)
			ui_toast("Pas encore sur la radio");
		else
			scan_zone((uint16_t)(sel - 2u));
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_APPS, 0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_scanlist_screen = {
	.name = "ab-scanlist", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
