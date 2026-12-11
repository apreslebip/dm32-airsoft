// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Partage on the radio: a zone of the codeplug sent by DMR data with the radio's zone sharing (ui_svc_zone_send,
// docs/spec/zone-share.md) to whom a card talks to on its DMR channel. What: the zones, then the quick messages (a
// texts record, zone-share.md 4.3, ui_svc_text_send). To whom: channel A, channel B (the dual watch's B), or both, A then B. Then PTT
// sends, as the simulator (ab_ptt_sync keeps it from the radio on the confirm screen). B's send goes with B selected
// (ui_dual_select: data in dual watch goes on the selected channel, as PTT), and the selection comes back when it is
// done. Envoi shows it going for at least the simulator's second and a half, until the last card's send is done,
// then Home says "<list> envoyé" (the radio's banner says whether it arrived); Back there stops what hasn't gone yet
// (ui_svc_zone_send_cancel). Reçu par radio (UX parcours n°3, 4): another radio's list or quick messages, opened from
// its banner; P1 adds it (a list is imported as a zone, a new one or the one an earlier send made; the quick messages
// replace ours), Back ignores it
#include <stdio.h>
#include <string.h>
#include "ab_msg.h"
#include "ab_partage.h"
#include "ab_store.h"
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
static uint8_t qui;		// 0 channel A, 1 channel B, 2 both (A then B)
static uint8_t card;		// the card being sent now: 0 A, 1 B
static uint8_t sel_back;	// the dual watch's selection before the send, given back after it
static bool quick;		// the quick messages, not a zone

static const char *const QUI[3] = { "canal A", "canal B", "canaux A et B" };

static bool apps_key(const input_event_t *ev)
{
	if (ev->gesture == GESTURE_PRESS)
		ui_go_apps(4);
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
			snprintf(m.count[i], sizeof m.count[i], "%u", (unsigned)AB_QUICK_MAX);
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
		quick = sel >= codeplug_zone_count();
		zone = sel;
		if (quick)
			snprintf(quoi, sizeof quoi, "Messages rapides");
		else if (!codeplug_zone_name(zone, quoi))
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
		qui = (uint8_t)sel2;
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
	ab_partage3_draw(quoi, QUI[qui], "PTT");
}

static void enter_partage3(void)
{
	ab_ptt_sync();
}

static bool dual_on(void)
{
#if CONFIG_DUAL_WATCH
	return ui_st.dual.on;
#else
	return false;
#endif
}

// Card c's DMR talk target: the view's for the card in use, else the codeplug's for B's channel. False: no DMR
// channel there (FM, the VFO, no B)
static bool target(uint8_t c, uint32_t *id, bool *group)
{
#if CONFIG_DMR
	const radio_view_t *v = ui_view();
	uint8_t in_use = 0;
#if CONFIG_DUAL_WATCH
	in_use = ui_st.dual.on ? ui_st.dual.sel : 0u;
#endif
	if (c == in_use && (c == 0 || dual_on())) {
		*id = v->dmr.target_id;
		*group = !v->dmr.target_private;
		return v->ch.mode == RADIO_MODE_DMR && *id != 0;
	}
#if CONFIG_DUAL_WATCH
	static channel_t ch;	// static: not on the UI task's stack
	contact_t k;
	const ui_dual_pane_t *p = &ui_st.dual.pane[c];
	if (!dual_on() || p->vfo || p->number == 0 || !codeplug_channel(p->number, &ch) || ch.mode != RADIO_MODE_DMR ||
	    ch.contact == 0 || !codeplug_contact(ch.contact, &k))
		return false;
	*id = k.id;
	*group = k.type != CONTACT_PRIVATE;
	return *id != 0;
#endif
#endif
	(void)c;
	(void)id;
	(void)group;
	return false;
}

// Card c's send: its channel selected (dual watch), the zone queued to its target
static bool send_card(uint8_t c)
{
	static char msg[32];
	uint32_t id = 0;
	bool group = true;
	if (!target(c, &id, &group)) {
		snprintf(msg, sizeof msg, "Pas de canal DMR sur %c", c ? 'B' : 'A');
		ui_toast(msg);
		return false;
	}
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on)
		ui_dual_select(c);
#endif
	uint8_t all = 0, n;
	if (quick) {
		const char *t[AB_QUICK_MAX];
		for (uint8_t i = 0; i < AB_QUICK_MAX; i++)
			t[i] = ab_quick_get(i);
		n = all = ui_svc_text_send("Messages rapides", t, AB_QUICK_MAX, id, group);
	} else {
		n = ui_svc_zone_send(zone, 0, false, id, group, &all);
	}
	if (n == 0) {
		ui_toast("Envoi impossible · réessayer");
		return false;
	}
	card = c;
	sent = n;
	total = all;
	return true;
}

static void give_back(void)
{
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on)
		ui_dual_select(sel_back);
#endif
}

static void send(void)
{
	if (!(ui_svc_features() & UI_FEAT_ZONE_SHARE)) {
		ui_toast("Partage absent de cette version");
		return;
	}
	sel_back = 0;
#if CONFIG_DUAL_WATCH
	sel_back = ui_st.dual.on ? ui_st.dual.sel : 0u;
#endif
	if (!send_card(qui == 1 ? 1u : 0u)) {
		give_back();
		return;
	}
	envoi_ms = ui_st.now_ms;
	ui_push(SCR_AB_ENVOI, 0);
	ab_ptt_sync();	// PTT back to the radio (released, it never keyed it)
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
	if (t >= ENVOI_END_MS && !ui_svc_zone_send_busy()) {
		if (qui == 2 && card == 0) {
			// A's send is done: B's now
			if (!send_card(1)) {
				give_back();
				ui_go_home();
				return;
			}
		} else {
			// as the simulator: Home once it went; the radio's banner says if it arrived (UI_EV_ZONE_SENT)
			static char msg[CODEPLUG_NAME_LEN + 12];
			give_back();
			ui_go_home();
			snprintf(msg, sizeof msg, "%s envoyé", quoi);
			ui_toast(msg);
			return;
		}
	}
	if (t > ENVOI_MS)
		t = ENVOI_MS;
	char count[24], hint[12];
	if (quick)
		snprintf(count, sizeof count, "%u messages", (unsigned)sent);
	else if (sent < total)	// the record holds what fits (zone-share.md 4)
		snprintf(count, sizeof count, "%u / %u canaux", (unsigned)sent, (unsigned)total);
	else
		snprintf(count, sizeof count, "%u %s", (unsigned)sent, sent > 1 ? "canaux" : "canal");
	// the simulator's step counter under the bar: round(progress * 3) / 3
	snprintf(hint, sizeof hint, "%u / 3", (unsigned)((t * 3u + ENVOI_MS / 2u) / ENVOI_MS));
	ab_envoi_draw(quoi, QUI[qui], count, (int)(t * 1000u / ENVOI_MS), hint);
	ui_dirty();	// the bar moves
}

static bool key_envoi(const input_event_t *ev)
{
	if (ev->action == ACT_BACK && ev->gesture == GESTURE_PRESS) {
		// the fragments not yet on the air stay in the queue; one already gone can't come back, and the other
		// radio drops a record missing a part (zone-share.md). Sent whole: the radio's banner says so at Home
		bool stopped = ui_svc_zone_send_cancel();
		give_back();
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

// --- Reçu par radio ---

static ui_zone_offer_t offer;
static char replaces[17];
static bool replacing;

static void plural(char *d, size_t n, unsigned k, const char *one, const char *many)
{
	snprintf(d, n, "%u %s", k, k > 1 ? many : one);
}

static void draw_recu(void)
{
	static ab_recu_t m;
	if (!ui_svc_zone_offer(&offer)) {
		ui_go_home();
		ui_toast("Plus rien à recevoir");	// expired, or answered elsewhere
		return;
	}
	memset(&m, 0, sizeof m);
	snprintf(m.name, sizeof m.name, "%s", offer.name);
	unsigned n = offer.texts ? offer.texts : offer.channels;
	if (offer.texts) {
		plural(m.count, sizeof m.count, n, "message", "messages");
		for (uint8_t i = 0; i < 2 && i < offer.texts; i++) {
			char t[33];
			if (ui_svc_zone_offer_text(offer.serial, i, t))
				snprintf(m.row[m.rows++], sizeof m.row[0], "%.*s", (int)sizeof m.row[0] - 1, t);
		}
		snprintf(m.hint, sizeof m.hint, "Remplace les messages rapides");
	} else {
		plural(m.count, sizeof m.count, n, "canal", "canaux");
		for (uint16_t i = 0; i < 2 && i < offer.channels; i++) {
			ui_zone_offer_ch_t c;
			if (ui_svc_zone_offer_channel(offer.serial, i, &c)) {
				snprintf(m.row[m.rows], sizeof m.row[0], "%s", c.name);
				m.hz[m.rows++] = c.rx_hz;
			}
		}
		if (offer.channel)
			snprintf(m.hint, sizeof m.hint, "S'ajoute à la liste de A");
		else if (replacing)
			snprintf(m.hint, sizeof m.hint, "Remplace la liste %s", replaces);
		else
			snprintf(m.hint, sizeof m.hint, "Nouvelle liste");
	}
	if (n > m.rows)
		snprintf(m.more, sizeof m.more, "+ %u %s", n - m.rows, n - m.rows > 1 ? "autres" : "autre");
	ab_recu_draw(&m);
}

static void enter_recu(void)
{
	replacing = false;
	if (!ui_svc_zone_offer(&offer))
		return;
	ui_svc_zone_offer_open(offer.serial);	// open: it doesn't expire while it is read
	replacing = ui_svc_zone_offer_replaces(offer.serial, replaces);
}

static void add(void)
{
	static char msg[40];
	if (!ui_svc_zone_offer(&offer))
		return;
	if (offer.texts) {
		for (uint8_t i = 0; i < AB_QUICK_MAX; i++) {
			char t[33];
			if (i < offer.texts && ui_svc_zone_offer_text(offer.serial, i, t)) {
				t[AB_QUICK_LEN] = 0;
				ab_quick_set(i, t);
			}
		}
		ui_svc_zone_offer_reject(offer.serial);	// taken: the offer is done
		ui_go_home();
		ui_toast("Messages rapides remplacés");
		return;
	}
	if (offer.in_band == 0) {
		ui_toast("Aucun canal dans les bandes de la radio");
		return;
	}
	if (!ui_svc_zone_offer_import(offer.serial, ui_view()->zone_index)) {
		ui_toast("Ecriture en cours : réessayer");
		return;
	}
	ui_go_home();
	snprintf(msg, sizeof msg, "Ajout de %s", offer.name);
	ui_toast(msg);	// the banner after it says what came in (UI_EV_ZONE_IMPORTED)
}

static bool key_recu(const input_event_t *ev)
{
	if (ev->gesture != GESTURE_PRESS)
		return ev->action != ACT_PTT && ev->action != ACT_MONITOR;
	switch (ev->action) {
	case ACT_NAV_LEFT:	// P1
		add();
		return true;
	case ACT_BACK:
		if (ui_svc_zone_offer(&offer))
			ui_svc_zone_offer_reject(offer.serial);
		ui_go_home();
		ui_toast("Ignoré");
		return true;
	case ACT_PTT:
	case ACT_MONITOR:
		return false;
	default:
		return true;
	}
}

const ui_scr_def_t ab_recu_screen = {
	.name = "ab-recu", .flags = SF_FIELD, .key = key_recu, .draw = draw_recu, .enter = enter_recu,
};
