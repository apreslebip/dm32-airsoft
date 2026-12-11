// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The Position app and Identité on the radio (drawn by ab_cmd.c), and the position they send (CONFIG_AB_POSITION).
//
// Position au commandement: Up / Down move between Partager, Envoyer par and Rythme; the knob changes the row
// selected, OK too (on Envoyer par it opens La position part par). La position part par: Up / Down choose A or B, OK
// takes it (refused on FM: no data there), the knob switches A / B. Identité (Réglages > Identité): the knob moves on
// the grid of roles, Up / Down by 4, OK keeps the role; Up from the first row selects the name, OK there opens Nom.
// Nom: the radio's name typed with repeated presses of a digit key (2 ABC ... 9 WXYZ, 0 a space, the same key within
// 0.9 s the next letter), * erases; OK writes it (the radio name of the codeplug) and returns to Identité, Back
// returns without it. P2 opens the apps, Back returns.
//
// Sending (ab_pos_tick, from every view): once on, the position goes as a Cursor on Target event (ab_cot.h) with the
// radio's role, one UDP datagram to the channel's talkgroup on the card chosen, every 1, 2 or 5 minutes and as soon as
// the radio has moved 15 m; or, at the rhythm Au PTT, after each transmission only. It needs a GPS fix with its time
// (UTC) and the card chosen on a DMR channel with a talkgroup or station. The data service sends on the channel PTT is
// on: when the card chosen is the other one, PTT is taken there for the send and given back once it is over, as
// Texte's "A et B" does (never while the user transmits). No toast for a send; Home's card shows the GPS mark
#include <stdio.h>
#include <string.h>
#include "ab_cmd.h"
#include "ab_cot.h"
#include "ab_field.h"
#include "ab_msg.h"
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
	uint8_t back;			// the pane PTT goes back to once the send is over (UI_DUAL_NONE: PTT not taken)
	bool tune;			// PTT taken to the card chosen, its channel not on the radio yet
	uint32_t tune_ms, tune_hz;	// since when, and that channel's frequency
} pos = { .back = 0xFFu };

void ab_pos_reset(void)
{
	memset(&pos, 0, sizeof pos);
	pos.back = 0xFFu;
}

static bool have_fix(uint32_t now_ms);
static const char *cant_send(void);

void ab_pos_see_tx(bool tx, bool tx_auto)
{
	bool user = tx && !tx_auto;
	if (pos.was_tx && !user) {
		pos.ptt_due = true;
		// rhythm Au PTT, a fix but nowhere to send it: the transmission's end says so (the simulator's pttUp)
		if (ab_pos_on() && ab_pos_rate() == AB_RATE_PTT && have_fix(ui_st.now_ms) && cant_send()[0] != '\0') {
			static char t[48];
			snprintf(t, sizeof t, "Pas envoyée · %s", cant_send());
			ui_toast(t);
		}
	}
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

static void card_chan(char card, ab_cmdc_card_t *k);

// Why it can't go on the card chosen, for the header and the toast ("" when it can), as the simulator's CMDWHY
static const char *cant_send(void)
{
#if CONFIG_AB_POSITION
	ab_cmdc_card_t k;
	card_chan(ab_pos_card(), &k);
	return !k.dmr ? "Pas de données en FM" : !k.has_to ? "Pas de groupe DMR" : "";
#else
	return "Pas sur cette radio";
#endif
}

bool ab_pos_can_send(void)
{
#if CONFIG_AB_POSITION
	return ab_pos_on() && cant_send()[0] == '\0';
#else
	return false;
#endif
}

bool ab_pos_borrowing(void)
{
	return pos.back != 0xFFu;
}

// The card's DMR line after its first word, as the simulator's line 3: " sur GOLF" (a group, its name in capitals),
// " avec Hulky" (private, the name as it is)
static void to_line(ab_cmdc_card_t *k, const char *name, bool priv)
{
	char t[AB_TEXT_MAX + 8];
	k->priv = priv;
	snprintf(t, sizeof t, " %s %s", priv ? "avec" : "sur", name);
	size_t n = strlen(t) < sizeof k->to ? strlen(t) : sizeof k->to - 1;
	for (size_t i = 0; i < n; i++)
		k->to[i] = !priv && i >= 5u && t[i] >= 'a' && t[i] <= 'z' ? (char)(t[i] - 'a' + 'A') : t[i];
	k->to[n] = '\0';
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
		k->has_to = k->dmr && p->target[0] != '\0';
		to_line(k, p->target, false);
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
	k->has_to = k->dmr && v->dmr.target_id != 0;
	char t[AB_TEXT_MAX];
	if (v->dmr.target_name[0])
		snprintf(t, sizeof t, "%s", v->dmr.target_name);
	else
		snprintf(t, sizeof t, "%s %lu", v->dmr.target_private ? "ID" : "TG", (unsigned long)v->dmr.target_id);
	to_line(k, t, v->dmr.target_private);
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
#define POS_TUNE_MS	3000u	// the card chosen's channel on the radio after PTT went there, at most

static void send(uint32_t now_ms)
{
	const radio_view_t *v = ui_view();
	if (!ab_pos_can_send() || ab_pos_card() != ptt_card() || v->ch.mode != RADIO_MODE_DMR || v->dmr.target_id == 0)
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

#if CONFIG_AB_POSITION
// PTT back where the user left it, unless they moved it meanwhile; never while transmitting
static void give_back(bool tx)
{
	if (pos.back == 0xFFu || tx)
		return;
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on && ptt_card() == pos.card)
		ui_dual_select(pos.back);
#endif
	pos.back = 0xFFu;
	pos.tune = false;
}

// PTT taken to the card chosen for its send: false when it can't be (no dual watch, a text send has it)
static bool borrow(uint32_t now_ms)
{
#if CONFIG_DUAL_WATCH
	char c = ab_pos_card();
	if (!ui_st.dual.on || ab_msg_borrowing())
		return false;
	pos.asked_ms = now_ms ? now_ms : 1u;	// a try: a channel never reached is tried again as a failed send is
	pos.back = ui_st.dual.sel;
	pos.card = c;
	pos.tune = true;
	pos.tune_ms = now_ms;
	pos.tune_hz = ui_st.dual.pane[c == 'B'].rx_hz;
	ui_dual_select(c == 'B');
	if (ptt_card() != c) {		// the watch refused the channel
		pos.back = 0xFFu;
		pos.tune = false;
		return false;
	}
	return true;
#else
	(void)now_ms;
	return false;
#endif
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
	if (pos.tune) {
		// PTT on the card chosen: once the radio is on its channel, the position goes; given up after TUNE_MS
		const radio_view_t *u = ui_view();
		if (ptt_card() == pos.card && u->ch.rx_hz == pos.tune_hz && have_fix(now_ms)) {
			pos.tune = false;
			send(now_ms);
		} else if (ptt_card() != pos.card || now_ms - pos.tune_ms >= POS_TUNE_MS) {
			pos.tune = false;
		}
	}
	if (!pos.tune && !pos.waiting)
		give_back(tx);
	if (!ab_pos_on() || tx || pos.tune || pos.waiting || !have_fix(now_ms))
		return;
	position_fix_t f;
	bool fx = position_fix(&f, now_ms) != POSITION_SRC_NONE;
	if (!ab_pos_due(ab_pos_rate(), now_ms, fx, fx ? f.lat : 0, fx ? f.lon : 0) || !ab_pos_can_send())
		return;
	if (ab_pos_card() == ptt_card())
		send(now_ms);
	else if (pos.back == 0xFFu)
		(void)borrow(now_ms);
#else
	(void)now_ms;
#endif
}

uint8_t ab_pos_home_mark(char card)
{
	if (!ab_pos_on() || ab_pos_card() != card)
		return AB_GPS_NONE;
	return have_fix(ui_st.now_ms) ? AB_GPS_FIX : AB_GPS_NOFIX;	// the fix only (green / grey), as the simulator
}

// --- Position au commandement ---

static uint8_t sel;

// "il y a 40 s · ±4 m" (the simulator's only line once on with a fix): the last one on air; before the first, the
// position about to go (now, its error)
static void when_sent(char *out, size_t n)
{
	uint32_t at = pos.sent_ms, err = pos.err_m;
#if CONFIG_AB_POSITION
	if (at == 0) {
		position_fix_t f;
		at = ui_st.now_ms;
		if (position_report(&f, &err, at) == POSITION_SRC_NONE)
			err = 0;
	}
#else
	if (at == 0)
		at = ui_st.now_ms;
#endif
	snprintf(out, n, "il y a %lu s · ±%lu m", (unsigned long)((ui_st.now_ms - at) / 1000u), (unsigned long)err);
}

static void draw_cmd(void)
{
	ab_cmd_t m;
	memset(&m, 0, sizeof m);
	m.sel = sel;
	m.on = ab_pos_on();
	m.card = ab_pos_card();
	m.rate = ab_pos_rate();
	// the simulator's order: off, then no GPS, then why it can't go
	m.state = !m.on ? AB_CMD_OFF : !have_fix(ui_st.now_ms) ? AB_CMD_NOFIX : !ab_pos_can_send() ? AB_CMD_NOSEND :
		  AB_CMD_SENT;
	if (m.state == AB_CMD_NOSEND)
		snprintf(m.when, sizeof m.when, "%s", cant_send());
	else if (m.state == AB_CMD_SENT)
		when_sent(m.when, sizeof m.when);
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
	static char t[40];
	snprintf(t, sizeof t, "Pas de données en FM · %c", card);
	ui_toast(t);
}

static void change(int d, bool ok)
{
	if (sel == 0) {
		ab_pos_set_on(!ab_pos_on());
		static char t[48];
		if (!ab_pos_on())
			snprintf(t, sizeof t, "Envoi coupé");
		else if (!have_fix(ui_st.now_ms))
			snprintf(t, sizeof t, "Pas de position GPS · se mettre à découvert");
		else if (!ab_pos_can_send())
			snprintf(t, sizeof t, "Pas envoyée · %s", cant_send());
		else
			snprintf(t, sizeof t, "Position envoyée · au PC");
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
			ui_go_apps(2);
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
	case ACT_ENC_STEP:	// the knob switches A / B (the simulator maps it to Down / Up)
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
		static char t[24];
		snprintf(t, sizeof t, "Position par · %c", l);
		ui_toast(t);
		return true;
	}
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(2);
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
	ui_svc_name_get(UI_NAME_RADIO, name);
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
		if (press)
			rsel = rsel == AB_IDENT_NAME ? 0 : (uint8_t)((rsel + 4u) % AB_ROLES);
		return true;
	case ACT_NAV_UP:		// from the first row (or the name), the name
		if (press)
			rsel = rsel == AB_IDENT_NAME || rsel < 4u ? AB_IDENT_NAME : (uint8_t)(rsel - 4u);
		return true;
	case ACT_ENC_STEP:
		rsel = rsel == AB_IDENT_NAME ? 0 : (uint8_t)((rsel + (ev->value > 0 ? 1u : AB_ROLES - 1u)) % AB_ROLES);
		return true;
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS && rsel == AB_IDENT_NAME) {
			ui_push(SCR_AB_IDNOM, 0);
		} else if (ev->gesture == GESTURE_PRESS) {
			ab_ident_set_role(rsel);
			static char t[40];
			snprintf(t, sizeof t, "Rôle · %s", ab_roles[rsel].name);
			ui_toast(t);
		}
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(7);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_identite_screen = {
	.name = "ab-identite", .flags = SF_FIELD, .key = key_identite, .draw = draw_identite, .enter = enter_identite,
};

// --- Nom (the radio's name) ---

#define TAP_MS		900u
#define NAME_MAX	CODEPLUG_RADIO_NAME_LEN		// what the codeplug keeps

static char nm[NAME_MAX + 1];
static uint8_t tap_key, tap_i;
static uint32_t tap_ms;

static void draw_idnom(void)
{
	ab_idnom_draw(nm);
}

static void enter_idnom(void)
{
	char name[CODEPLUG_NAME_LEN + 1];
	ui_svc_name_get(UI_NAME_RADIO, name);
	size_t n = strnlen(name, NAME_MAX);
	memcpy(nm, name, n);
	nm[n] = '\0';
	tap_key = 0;
}

static void tap(uint8_t d)
{
	static const char *const let[10] = { " ", "1", "ABC", "DEF", "GHI", "JKL", "MNO", "PQRS", "TUV", "WXYZ" };
	size_t n = strlen(nm);
	uint32_t now = ui_st.now_ms;
	if (n >= NAME_MAX)		// at the limit nothing moves, not even the last letter's cycle (the simulator)
		return;
	if (tap_key == d + 1u && now - tap_ms < TAP_MS && n > 0) {
		tap_i++;
		nm[--n] = '\0';
	} else {
		tap_key = (uint8_t)(d + 1u);
		tap_i = 0;
	}
	tap_ms = now;
	const char *l = let[d];
	nm[n] = l[tap_i % strlen(l)];
	nm[n + 1] = '\0';
}

static void save_name(void)
{
	static char msg[32];
	if (nm[0] && !ui_svc_name_set(UI_NAME_RADIO, nm)) {
		ui_toast("Ecriture en cours : réessayer");
		return;
	}
	char name[CODEPLUG_NAME_LEN + 1];
	if (nm[0])
		snprintf(name, sizeof name, "%s", nm);
	else
		ui_svc_name_get(UI_NAME_RADIO, name);	// an empty name keeps the one there, as the simulator
	snprintf(msg, sizeof msg, "Nom : %s", name);
	ui_pop();
	ui_toast(msg);
}

static bool key_idnom(const input_event_t *ev)
{
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
		if (ev->gesture == GESTURE_PRESS)
			tap((uint8_t)(ev->action - ACT_DIGIT_0));
		return true;
	}
	switch (ev->action) {
	case ACT_QUICK:		// *
		if (ev->gesture == GESTURE_PRESS && nm[0]) {
			nm[strlen(nm) - 1] = '\0';
			tap_key = 0;
		}
		return true;
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS)
			save_name();
		return true;
	case ACT_NAV_UP:
	case ACT_NAV_DOWN:
	case ACT_ENC_STEP:
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(7);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_idnom_screen = {
	.name = "ab-idnom", .flags = SF_FIELD, .key = key_idnom, .draw = draw_idnom, .enter = enter_idnom,
};
