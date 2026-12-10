// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Partage on the radio: a zone of the codeplug sent by DMR data with the radio's zone sharing (ui_svc_zone_send,
// docs/spec/zone-share.md) to whom A talks to on its DMR channel. What: the zones, then the quick messages (not on the
// radio yet). To whom: channel A (B, and A and B, not yet). Then PTT sends, as the simulator (ab_ptt_sync keeps it
// from the radio on the confirm screen), and Envoi shows it going for the simulator's second and a half before Home,
// where the radio's banner says whether it went; Back there stops what hasn't gone yet (ui_svc_zone_send_cancel)
#include <stdio.h>
#include <string.h>
#include "ab_msg.h"
#include "ab_partage.h"
#include "codeplug/codeplug.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define ENVOI_MS	1500u
#define ENVOI_END_MS	1700u

static uint16_t sel, sel2;
static uint16_t zone;
static char quoi[CODEPLUG_NAME_LEN + 1];
static uint8_t sent, total;
static uint32_t envoi_ms;

static const char *const QUI[3] = { "canal A", "canal B", "canaux A et B" };

static bool apps_key(const input_event_t *ev)
{
	if (ev->gesture == GESTURE_PRESS)
		ui_push(SCR_AB_APPS, 0);
	return true;
}

// --- Quoi ? ---

static uint16_t rows(void)
{
	return (uint16_t)(codeplug_zone_count() + 1u);	// the zones, then the quick messages
}

static void draw_partage(void)
{
	static ab_partage_t m;
	memset(&m, 0, sizeof m);
	uint16_t n = rows(), first = sel >= AB_PARTAGE_MAX ? (uint16_t)(sel - AB_PARTAGE_MAX + 1u) : 0u;
	uint16_t zones = codeplug_zone_count();
	for (uint16_t r = first; r < n && m.n < AB_PARTAGE_MAX; r++) {
		uint8_t i = m.n++;
		if (r < zones) {
			zone_t z;
			if (codeplug_zone(r, &z)) {
				snprintf(m.name[i], sizeof m.name[i], "%s", z.name);
				snprintf(m.count[i], sizeof m.count[i], "%u %s", (unsigned)z.count,
					 z.count > 1 ? "canaux" : "canal");
			}
		} else {
			snprintf(m.name[i], sizeof m.name[i], "Messages rapides");
		}
		if (r == sel)
			m.sel = i;
	}
	ab_partage_draw(&m);
}

static void enter_partage(void)
{
	sel = 0;
}

static bool key_partage(const input_event_t *ev)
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
		return true;
	case ACT_SELECT:
		if (ev->gesture != GESTURE_PRESS)
			return true;
		if (sel >= codeplug_zone_count()) {
			ui_toast("Pas encore sur la radio");
			return true;
		}
		zone = sel;
		if (!codeplug_zone_name(zone, quoi))
			quoi[0] = 0;
		ui_push(SCR_AB_PARTAGE2, 0);
		return true;
	case ACT_NAV_RIGHT:
		return apps_key(ev);
	default:
		return false;
	}
}

const ui_scr_def_t ab_partage_screen = {
	.name = "ab-partage", .flags = SF_FIELD, .key = key_partage, .draw = draw_partage, .enter = enter_partage,
};

// --- A qui ? ---

static const char *mode_name(uint8_t mode)
{
#if CONFIG_DMR
	if (mode == RADIO_MODE_DMR)
		return "DMR";
#endif
	(void)mode;
	return "FM";
}

// The cards' channels: A the channel in use, or the dual watch's two panes
static void draw_partage2(void)
{
	static ab_partage_ch_t a, b;
	memset(&a, 0, sizeof a);
	memset(&b, 0, sizeof b);
	const radio_view_t *v = ui_view();
	snprintf(a.list, sizeof a.list, "%s", v->vfo ? "VFO" : v->zone_name);
	snprintf(a.name, sizeof a.name, "%s", v->ch.name);
	a.hz = v->ch.rx_hz;
	snprintf(a.mode, sizeof a.mode, "%s", mode_name(v->ch.mode));
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on) {
		// A is pane 0 on top, B pane 1, as Home shows them
		ab_partage_ch_t *c[2] = { &a, &b };
		for (int i = 0; i < 2; i++) {
			const ui_dual_pane_t *o = &ui_st.dual.pane[i];
			snprintf(c[i]->list, sizeof c[i]->list, "%s", o->zone);
			snprintf(c[i]->name, sizeof c[i]->name, "%s", o->name);
			c[i]->hz = o->rx_hz;
			snprintf(c[i]->mode, sizeof c[i]->mode, "%s", mode_name(o->mode));
		}
	}
#endif
	ab_partage2_draw(quoi, &a, &b, (uint8_t)sel2);
}

static void enter_partage2(void)
{
	sel2 = 0;
}

static bool key_partage2(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			sel2 = (uint16_t)((sel2 + (ev->action == ACT_NAV_DOWN ? 1u : 2u)) % 3u);
		return true;
	case ACT_ENC_STEP:
		return true;
	case ACT_SELECT:
		if (ev->gesture != GESTURE_PRESS)
			return true;
		if (sel2 != 0)
			ui_toast("Pas encore sur la radio");	// the send goes on the channel in use only
		else
			ui_push(SCR_AB_PARTAGE3, 0);
		return true;
	case ACT_NAV_RIGHT:
		return apps_key(ev);
	default:
		return false;
	}
}

const ui_scr_def_t ab_partage2_screen = {
	.name = "ab-partage2", .flags = SF_FIELD, .key = key_partage2, .draw = draw_partage2, .enter = enter_partage2,
};

// --- Confirm ---

static void draw_partage3(void)
{
	ab_partage3_draw(quoi, QUI[0], "PTT");
}

static void enter_partage3(void)
{
	ab_ptt_sync();
}

static void send(void)
{
	const radio_view_t *v = ui_view();
	if (!(ui_svc_features() & UI_FEAT_ZONE_SHARE)) {
		ui_toast("Pas encore sur la radio");
		return;
	}
#if CONFIG_DMR
	if (v->ch.mode != RADIO_MODE_DMR || v->dmr.target_id == 0) {
		ui_toast("Pas de canal DMR sur A");
		return;
	}
	uint8_t all = 0;
	uint8_t n = ui_svc_zone_send(zone, 0, false, v->dmr.target_id, !v->dmr.target_private, &all);
	if (n == 0) {
		ui_toast("Envoi impossible · réessayer");
		return;
	}
	sent = n;
	total = all;
	envoi_ms = ui_st.now_ms;
	ui_push(SCR_AB_ENVOI, 0);
	ab_ptt_sync();	// PTT back to the radio (released, it never keyed it)
#else
	(void)v;
	ui_toast("Pas de canal DMR sur A");
#endif
}

static bool key_partage3(const input_event_t *ev)
{
	switch (ev->action) {
	case ACT_PTT:
		if (ev->gesture == GESTURE_DOWN)
			send();
		return true;
	case ACT_NAV_RIGHT:
		apps_key(ev);
		ab_ptt_sync();
		return true;
	case ACT_BACK:
		if (ev->gesture == GESTURE_PRESS) {
			ui_pop();
			ab_ptt_sync();
		}
		return true;
	case ACT_SELECT:
	case ACT_NAV_UP:
	case ACT_NAV_DOWN:
	case ACT_ENC_STEP:
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_partage3_screen = {
	.name = "ab-partage3", .flags = SF_FIELD, .key = key_partage3, .draw = draw_partage3, .enter = enter_partage3,
};

// --- Sending ---

static void draw_envoi(void)
{
	uint32_t t = ui_st.now_ms - envoi_ms;
	if (t >= ENVOI_END_MS) {
		// as the simulator: Home once it went; the radio's banner says if it arrived (UI_EV_ZONE_SENT)
		ui_go_home();
		return;
	}
	char hint[24];
	if (sent < total)	// the record holds what fits (zone-share.md 4)
		snprintf(hint, sizeof hint, "%u / %u canaux", (unsigned)sent, (unsigned)total);
	else
		snprintf(hint, sizeof hint, "%u %s", (unsigned)sent, sent > 1 ? "canaux" : "canal");
	ab_envoi_draw(quoi, QUI[0], (int)(t >= ENVOI_MS ? 1000u : t * 1000u / ENVOI_MS), hint);
	ui_dirty();	// the bar moves
}

static bool key_envoi(const input_event_t *ev)
{
	if (ev->action == ACT_BACK && ev->gesture == GESTURE_PRESS) {
		// the fragments not yet on the air stay in the queue; one already gone can't come back, and the other
		// radio drops a record missing a part (zone-share.md). Sent whole: the radio's banner says so at Home
		bool stopped = ui_svc_zone_send_cancel();
		ui_go_home();
		if (stopped)
			ui_toast("Envoi arrêté");
		return true;
	}
	return ev->action != ACT_BACK;
}

const ui_scr_def_t ab_envoi_screen = {
	.name = "ab-envoi", .flags = SF_FIELD, .key = key_envoi, .draw = draw_envoi,
};
