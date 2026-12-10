// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The Position app and Identité on the radio (drawn by ab_cmd.c), and the position they send (CONFIG_AB_POSITION).
//
// Position au commandement: Up / Down move between Partager, Envoyer par and Rythme; the knob changes the row
// selected, OK too (on Envoyer par it opens La position part par). La position part par: Up / Down choose A or B, OK
// takes it (refused on FM: no data there). Identité (Réglages > Identité): the knob moves on the grid of roles, Up /
// Down by 4, OK keeps the role. P2 opens the apps, Back returns.
//
// Sending (ab_pos_tick, from every view): once on, the position goes as a Cursor on Target event (ab_cot.h) with the
// radio's role, one UDP datagram to the channel's talkgroup on the card chosen, every 1, 2 or 5 minutes and as soon as
// the radio has moved 15 m; or, at the rhythm Au PTT, after each transmission only. It needs a GPS fix with its time
// (UTC) and the card chosen to be the one PTT transmits on, in DMR: the data service sends on that channel only. No
// toast for a send; Home's card shows the GPS mark
#include <stdio.h>
#include <string.h>
#include "ab_cmd.h"
#include "ab_cot.h"
#include "ab_field.h"
#include "ab_pos.h"
#include "codeplug/codeplug.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"
#if CONFIG_AB_POSITION
#include "dmr/dmr_data_api.h"
#include "position/position.h"
#endif

// --- The position sent ---

static struct {
	uint32_t asked_ms;		// when the last event was handed to the data service (0: none yet)
	uint32_t sent_ms;		// when one last went on air (0: none yet)
	uint32_t err_m;			// its error
	int32_t lat, lon;		// where it was, exact (the reference for the 15 m)
	bool waiting;			// handed over, its end not seen yet
	bool ptt_due;			// rhythm Au PTT: a transmission of the user's ended since the last send on air
	bool was_tx;			// the user's own transmission (not tx_auto) seen on the last view
	uint32_t hz, dst;		// the channel it was handed over on: its frequency, mode and target
	uint8_t mode;
	char card;
} pos;

void ab_pos_reset(void)
{
	memset(&pos, 0, sizeof pos);
}

void ab_pos_see_tx(bool tx, bool tx_auto)
{
	bool user = tx && !tx_auto;
	if (pos.was_tx && !user)
		pos.ptt_due = true;
	pos.was_tx = user;
}

void ab_pos_asked(uint32_t now_ms, int32_t lat, int32_t lon)
{
	pos.asked_ms = now_ms ? now_ms : 1u;
	pos.waiting = true;
	pos.lat = lat;
	pos.lon = lon;
}

void ab_pos_done(bool ok, uint32_t now_ms)
{
	pos.waiting = false;
	if (ok) {
		pos.sent_ms = now_ms ? now_ms : 1u;
		pos.ptt_due = false;	// a failed one is tried again at the next due time
	}
}

// Meters between two positions (1e-7 degree), flat over a game site
static uint32_t moved_m(int32_t lat0, int32_t lon0, int32_t lat1, int32_t lon1)
{
	float y = (float)(lat1 - lat0) * 0.011132f, x = (float)(lon1 - lon0) * 0.011132f;
	float a = (float)lat0 * 1.7453293e-9f, a2 = a * a;	// radians
	x *= 1.0f - a2 / 2.0f + a2 * a2 / 24.0f - a2 * a2 * a2 / 720.0f;
	float d2 = x * x + y * y;
	return d2 >= 225.0f ? 15u : (uint32_t)(d2 / 15.0f);	// only "15 m or more" matters
}

bool ab_pos_due(uint8_t rate, uint32_t now_ms, bool fix, int32_t lat, int32_t lon)
{
	static const uint32_t period[AB_RATES] = { 60000u, 120000u, 300000u, 0 };
	if (pos.asked_ms == 0)
		return rate != AB_RATE_PTT || pos.ptt_due;
	uint32_t since = now_ms - pos.asked_ms;
	if (since < 10000u)	// a failed send is tried again, not before 10 s
		return false;
	if (rate >= AB_RATE_PTT)
		return pos.ptt_due;
	if (since >= period[rate])
		return true;
	// moved: 15 m from the last one, and not more often than every 30 s
	return fix && since >= 30000u && moved_m(pos.lat, pos.lon, lat, lon) >= 15u;
}

// The card PTT transmits on: 'A', or 'B' when the dual watch's B is selected
static char ptt_card(void)
{
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on && ui_st.dual.sel)
		return 'B';
#endif
	return 'A';
}

bool ab_pos_can_send(void)
{
#if CONFIG_AB_POSITION
	const radio_view_t *v = ui_view();
	return ab_pos_on() && ab_pos_card() == ptt_card() && v->ch.mode == RADIO_MODE_DMR && v->dmr.target_id != 0;
#else
	return false;
#endif
}

// Why it can't go, for the header and the toast ("" when it can)
static const char *cant_send(void)
{
#if CONFIG_AB_POSITION
	static char t[32];
	const radio_view_t *v = ui_view();
	if (ab_pos_card() != ptt_card())
		snprintf(t, sizeof t, "PTT n'est pas sur %c", ab_pos_card());
	else if (v->ch.mode != RADIO_MODE_DMR)
		snprintf(t, sizeof t, "Pas de données en FM");
	else if (v->dmr.target_id == 0)
		snprintf(t, sizeof t, "Pas de groupe DMR");
	else
		t[0] = 0;
	return t;
#else
	return "Pas sur cette radio";
#endif
}

// A card's channel: its name, whether it is DMR, its list, frequency and talkgroup
static void card_chan(char card, ab_cmdc_card_t *k)
{
	const radio_view_t *v = ui_view();
	memset(k, 0, sizeof *k);
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on && card != ptt_card()) {
		const ui_dual_pane_t *p = &ui_st.dual.pane[card == 'B'];
		snprintf(k->name, sizeof k->name, "%s", p->name);
		snprintf(k->list, sizeof k->list, "%s", p->zone);
		k->hz = p->rx_hz;
		k->dmr = p->mode == RADIO_MODE_DMR;
		snprintf(k->to, sizeof k->to, " · %s", p->target);
		return;
	}
#endif
	if (card != ptt_card())
		return;		// no B without the dual watch
	snprintf(k->name, sizeof k->name, "%s", v->ch.name);
	snprintf(k->list, sizeof k->list, "%s", v->zone_name);
	k->hz = v->ch.rx_hz;
#if CONFIG_DMR
	k->dmr = v->ch.mode == RADIO_MODE_DMR;
	if (v->dmr.target_name[0])
		snprintf(k->to, sizeof k->to, " · %s", v->dmr.target_name);
	else
		snprintf(k->to, sizeof k->to, " · TG %lu", (unsigned long)v->dmr.target_id);
#endif
}

// A position now with its time (UTC: the event needs it): the GPS, or a host feeding NMEA
static bool have_fix(uint32_t now_ms)
{
#if CONFIG_AB_POSITION
	position_fix_t f;
	uint32_t d, t;
	return position_fix(&f, now_ms) != POSITION_SRC_NONE && position_utc_fields(&d, &t, now_ms);
#else
	(void)now_ms;
	return false;
#endif
}

#if CONFIG_AB_POSITION
static void send(uint32_t now_ms)
{
	const radio_view_t *v = ui_view();
	if (!ab_pos_can_send())
		return;
	dmr_req_state_t st = dmr_data_udp_state();
	if (st == DMR_REQ_QUEUED || st == DMR_REQ_SENDING)
		return;
	position_fix_t f, x;
	uint32_t err = 0, date = 0, hms = 0;
	if (position_report(&f, &err, now_ms) == POSITION_SRC_NONE || position_fix(&x, now_ms) == POSITION_SRC_NONE ||
	    !position_utc_fields(&date, &hms, now_ms))
		return;
	char name[CODEPLUG_NAME_LEN + 1];
	codeplug_radio_name(name);
	ab_cot_t c = { codeplug_dmr_id(), name, ab_roles[ab_ident_role()].atak, f.lat, f.lon, err, date, hms };
	static char ev[DMR_DATA_UDP_MAX];
	size_t n = ab_cot_build(ev, sizeof ev, &c);
	if (n == 0 || c.id == 0 ||
	    !dmr_data_send_udp(v->dmr.target_id, !v->dmr.target_private, AB_COT_PORT, AB_COT_PORT, (const uint8_t *)ev, n))
		return;
	ab_pos_asked(now_ms, x.lat, x.lon);	// the exact position: the report's may be blurred (ambiguity)
	pos.err_m = err;
	pos.hz = v->ch.rx_hz;
	pos.dst = v->dmr.target_id;
	pos.mode = v->ch.mode;
	pos.card = ptt_card();
}
#endif

void ab_pos_tick(const radio_view_t *v, uint32_t now_ms)
{
	bool tx = v->state == RS_TX;
	ab_pos_see_tx(tx, v->tx_auto);
#if CONFIG_AB_POSITION
	if (pos.waiting) {
		// still queued when sending went off, or the card or channel it was meant for changed: withdrawn
		const radio_view_t *u = ui_view();
		if (!ab_pos_can_send() || pos.card != ptt_card() || pos.hz != u->ch.rx_hz || pos.mode != u->ch.mode ||
		    pos.dst != u->dmr.target_id)
			(void)dmr_data_udp_cancel();
		dmr_req_state_t st = dmr_data_udp_state();
		if (st == DMR_REQ_OK || st == DMR_REQ_FAILED)
			ab_pos_done(st == DMR_REQ_OK, now_ms);
	}
	if (!ab_pos_on() || tx || !have_fix(now_ms))
		return;
	position_fix_t f;
	bool fx = position_fix(&f, now_ms) != POSITION_SRC_NONE;
	if (ab_pos_due(ab_pos_rate(), now_ms, fx, fx ? f.lat : 0, fx ? f.lon : 0))
		send(now_ms);
#else
	(void)now_ms;
#endif
}

uint8_t ab_pos_home_mark(char card)
{
	if (!ab_pos_on() || ab_pos_card() != card)
		return AB_GPS_NONE;
	return ab_pos_can_send() && have_fix(ui_st.now_ms) ? AB_GPS_FIX : AB_GPS_NOFIX;
}

// --- Position au commandement ---

static uint8_t sel;

static void draw_cmd(void)
{
	ab_cmd_t m;
	memset(&m, 0, sizeof m);
	m.sel = sel;
	m.on = ab_pos_on();
	m.card = ab_pos_card();
	m.rate = ab_pos_rate();
	m.state = !m.on ? AB_CMD_OFF : !ab_pos_can_send() ? AB_CMD_NOSEND : have_fix(ui_st.now_ms) ? AB_CMD_SENT :
		  AB_CMD_NOFIX;
	if (m.state == AB_CMD_NOSEND)
		snprintf(m.when, sizeof m.when, "%s", cant_send());
	else if (pos.sent_ms != 0)
		snprintf(m.when, sizeof m.when, "il y a %lu s · ±%lu m", (unsigned long)((ui_st.now_ms - pos.sent_ms) / 1000u),
			 (unsigned long)pos.err_m);
	else
		snprintf(m.when, sizeof m.when, "Bientôt envoyée");
	ab_cmdc_card_t k;
	card_chan(m.card, &k);
	snprintf(m.chan, sizeof m.chan, "%s", k.name[0] ? k.name : "—");
	ab_cmd_draw(&m);
}

static void enter_cmd(void)
{
	uint16_t a = ui_frame()->arg;
	sel = a < 3 ? (uint8_t)a : 0;
}

static void fm_refused(char card)
{
	char t[40];
	snprintf(t, sizeof t, "Pas de données en FM · %c", card);
	ui_toast(t);
}

static void change(int d, bool ok)
{
	if (sel == 0) {
		ab_pos_set_on(!ab_pos_on());
		char t[48];
		if (ab_pos_on() && !ab_pos_can_send())
			snprintf(t, sizeof t, "Pas envoyée · %s", cant_send());
		else
			snprintf(t, sizeof t, "%s", !ab_pos_on() ? "Envoi coupé" : have_fix(ui_st.now_ms) ?
				 "Position envoyée · au PC" : "Pas de position GPS · se mettre à découvert");
		ui_toast(t);
	} else if (sel == 1) {
		if (ok) {
			ui_push(SCR_AB_CMDC, ab_pos_card() == 'A' ? 0 : 1);
			return;
		}
		char o = ab_pos_card() == 'A' ? 'B' : 'A';
		ab_cmdc_card_t k;
		card_chan(o, &k);
		if (!k.dmr)
			fm_refused(o);
		else
			ab_pos_set_card(o);
	} else {
		ab_pos_set_rate((uint8_t)((ab_pos_rate() + (d < 0 ? AB_RATES - 1u : 1u)) % AB_RATES));
	}
}

static bool key_cmd(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			sel = (uint8_t)((sel + (ev->action == ACT_NAV_DOWN ? 1u : 2u)) % 3u);
		return true;
	case ACT_ENC_STEP:
		change(ev->value > 0 ? 1 : -1, false);
		return true;
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS)
			change(1, true);
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_APPS, 0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_cmd_screen = {
	.name = "ab-cmd", .flags = SF_FIELD, .key = key_cmd, .draw = draw_cmd, .enter = enter_cmd,
};

// --- La position part par ---

static uint8_t csel;

static void draw_cmdc(void)
{
	ab_cmdc_t m;
	memset(&m, 0, sizeof m);
	m.sel = csel;
	m.cur = ab_pos_card();
	card_chan('A', &m.c[0]);
	card_chan('B', &m.c[1]);
	ab_cmdc_draw(&m);
}

static void enter_cmdc(void)
{
	csel = ui_frame()->arg ? 1 : 0;
}

static bool key_cmdc(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			csel = (uint8_t)(1u - csel);
		return true;
	case ACT_ENC_STEP:
		csel = (uint8_t)(1u - csel);
		return true;
	case ACT_SELECT: {
		if (ev->gesture != GESTURE_PRESS)
			return true;
		char l = csel ? 'B' : 'A';
		ab_cmdc_card_t k;
		card_chan(l, &k);
		if (!k.dmr) {
			fm_refused(l);
			return true;
		}
		ab_pos_set_card(l);
		ui_pop();
		char t[24];
		snprintf(t, sizeof t, "Position par · %c", l);
		ui_toast(t);
		return true;
	}
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_APPS, 0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_cmdc_screen = {
	.name = "ab-cmdc", .flags = SF_FIELD, .key = key_cmdc, .draw = draw_cmdc, .enter = enter_cmdc,
};

// --- Identité ---

static uint8_t rsel;

static void draw_identite(void)
{
	ab_identite_t m;
	memset(&m, 0, sizeof m);
#if CONFIG_DMR
	uint32_t id = codeplug_dmr_id();
#else
	uint32_t id = 0;	// an FM-only build stores no DMR ID
#endif
	if (id)
		snprintf(m.id, sizeof m.id, "ID %lu", (unsigned long)id);
	else
		snprintf(m.id, sizeof m.id, "Pas d'ID DMR");
	char name[CODEPLUG_NAME_LEN + 1];
	codeplug_radio_name(name);
	snprintf(m.name, sizeof m.name, "%s", name);
	m.role = ab_ident_role();
	m.sel = rsel;
	ab_identite_draw(&m);
}

static void enter_identite(void)
{
	rsel = ab_ident_role();
}

static bool key_identite(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			rsel = (uint8_t)((rsel + (ev->action == ACT_NAV_DOWN ? 4u : AB_ROLES - 4u)) % AB_ROLES);
		return true;
	case ACT_ENC_STEP:
		rsel = (uint8_t)((rsel + (ev->value > 0 ? 1u : AB_ROLES - 1u)) % AB_ROLES);
		return true;
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS) {
			ab_ident_set_role(rsel);
			char t[40];
			snprintf(t, sizeof t, "Rôle · %s", ab_roles[rsel].name);
			ui_toast(t);
		}
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_APPS, 0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_identite_screen = {
	.name = "ab-identite", .flags = SF_FIELD, .key = key_identite, .draw = draw_identite, .enter = enter_identite,
};
