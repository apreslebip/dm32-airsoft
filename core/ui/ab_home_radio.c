// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Home's model (ab_home.h) from the radio's view and the UI's state: what the simulator's home() shows, with the
// radio's own data in place of the simulator's examples
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "ab_call.h"
#include "ab_home_radio.h"
#include "ab_ident.h"
#include "ab_pos.h"
#include "ab_team.h"
#include "ui_svc.h"
#include "radio/radio.h"
#include "radio/scan.h"

static void copy(char *d, size_t n, const char *s)
{
	snprintf(d, n, "%s", s != NULL ? s : "");
}

static void upper(char *s)
{
	for (; *s; s++)
		if ((unsigned char)*s < 0x80)
			*s = (char)toupper((unsigned char)*s);
}

// 438.250 and its last digits "00": the frequency to the kHz, then the tens of Hz small (.fd)
static void freq(uint32_t hz, char *main, size_t n, char sub[4])
{
	snprintf(main, n, "%lu.%03lu", (unsigned long)(hz / 1000000u), (unsigned long)(hz / 1000u % 1000u));
	snprintf(sub, 4, "%02lu", (unsigned long)(hz / 10u % 100u));
}

// The S-meter's lit squares, 16 from -120 to -60 dBm (0 dBm: not known)
static uint8_t meter(int16_t dbm)
{
	if (dbm == 0 || dbm <= -120)
		return 0;
	int n = (dbm + 120) * 16 / 60;
	return (uint8_t)(n > 16 ? 16 : n);
}

static void tone(const subtone_t *t, char *d, size_t n)
{
	if (t->type == TONE_CTCSS)
		snprintf(d, n, "CTCSS %u.%u", t->value / 10u, t->value % 10u);
	else if (t->type == TONE_DCS || t->type == TONE_DCS_INV)
		snprintf(d, n, "DCS %03o%s", t->value, t->type == TONE_DCS_INV ? "I" : "");
	else
		copy(d, n, "CTCSS OFF");
}

// The card PTT goes out on: the channel in use, expanded
static void card_main(const radio_view_t *v, ab_chan_card_t *c, ab_card_kind_t kind)
{
	memset(c, 0, sizeof *c);
	c->kind = kind;
	c->expanded = true;
	copy(c->list, sizeof c->list, v->vfo ? "VFO" : v->zone_name);
	copy(c->state, sizeof c->state, v->state == RS_RX ? "RX" : "PTT");
#if CONFIG_DMR
	if (v->ch.mode == RADIO_MODE_DMR && ab_off_mission(v)) {
		// a channel out of the mission (noted, typed in: no talkgroup of its own): its name, and its color code and
		// timeslot where FM shows the CTCSS
		copy(c->big, sizeof c->big, v->ch.name);
		snprintf(c->to, sizeof c->to, "CC %u · INT %u", (unsigned)v->ch.color_code, (unsigned)v->ch.timeslot);
	} else if (v->ch.mode == RADIO_MODE_DMR) {
		bool named = v->dmr.target_name[0] != '\0';
		if (named)
			copy(c->big, sizeof c->big, v->dmr.target_name);
		else
			snprintf(c->big, sizeof c->big, "%s %lu", v->dmr.target_private ? "ID" : "TG",
				 (unsigned long)v->dmr.target_id);
		upper(c->big);
		if (v->dmr.target_private) {
			// a call to one player alone, in amber, so it is never taken for the group (UX: DMR 2, "Destinataire
			// gardé"): "Privé avec Hulky", his name as written
			c->amber = true;
			if (named)
				snprintf(c->to, sizeof c->to, "Privé avec %.*s", (int)(sizeof c->to - 12), v->dmr.target_name);
			else
				snprintf(c->to, sizeof c->to, "Privé avec ID %lu", (unsigned long)v->dmr.target_id);
		} else {
			// "Public sur GOLF": the talkgroup PTT goes to
			copy(c->to_em, sizeof c->to_em, "Public");
			snprintf(c->to, sizeof c->to, " sur %.*s", (int)(sizeof c->to - 6), c->big);
		}
	} else
#endif
	{
		copy(c->big, sizeof c->big, v->ch.name);
		tone(&v->ch.tx_tone, c->to, sizeof c->to);
	}
	freq(v->ch.rx_hz, c->freq, sizeof c->freq, c->freq_sub);
	snprintf(c->tag2, sizeof c->tag2, "POWER %s", ui_power_name(v->power, v->ch.tx_hz));
	upper(c->tag2);
	c->smeter = v->state == RS_RX ? meter(v->rssi_dbm) : 0;
}

#if CONFIG_DUAL_WATCH
// The other channel of the dual watch, compact: "HAUTE · 446.006" and its last digits
static void card_other(const ui_dual_pane_t *p, ab_chan_card_t *c, ab_card_kind_t kind)
{
	memset(c, 0, sizeof *c);
	c->kind = kind;
	copy(c->list, sizeof c->list, p->zone);
	copy(c->state, sizeof c->state, p->rx ? "RX" : "écoute");
	char f[12];
	freq(p->rx_hz, f, sizeof f, c->freq_sub);
	// B's sound cut (* on Home): " · muet" after it
	snprintf(c->line, sizeof c->line, "%.*s · %s%s", (int)(sizeof c->line - 24), p->name, f,
		 kind == AB_CARD_B && ab_widget_muted() ? " · muet" : "");
	if (kind == AB_CARD_B && ab_widget_muted())
		c->freq_sub[0] = '\0';		// the line goes on after the frequency: no small digits in the middle
	c->smeter = p->rx ? meter(p->rssi_dbm) : 0;
}
#endif

static bool scan_ptt;		// ab_scan_ptt
static bool widget_mute;	// ab_widget_muted
static char scan_name[24], scan_to[16];	// ab_scan_label_set

bool ab_scan_ptt(const ui_state_t *s)
{
	if (!s->scanning)
		scan_ptt = false;
	return scan_ptt;
}

void ab_scan_ptt_set(bool on)
{
	scan_ptt = on;
	(void)ui_svc_scan_take(on);	// the radio's PTT follows: on the scan's signal, or on A
}

void ab_scan_label_set(const char *name, const char *to)
{
	snprintf(scan_name, sizeof scan_name, "%s", name);
	snprintf(scan_to, sizeof scan_to, "%s", to);
}

const char *ab_scan_name(const radio_view_t *v)
{
	return scan_name[0] != '\0' ? scan_name : v->zone_name;
}

// The scan card's title and sub-line: what Scan · liste chose, else (a scan from a key) the radio's zone
static void scan_label(const radio_view_t *v, const ui_state_t *s, ab_chan_card_t *c)
{
	if (!s->scanning)
		scan_name[0] = scan_to[0] = '\0';
	if (scan_name[0] != '\0') {
		snprintf(c->list, sizeof c->list, "Scan · %s", scan_name);
		copy(c->to, sizeof c->to, scan_to);
	} else {
		snprintf(c->list, sizeof c->list, "Scan · %s", v->zone_name);
		snprintf(c->to, sizeof c->to, "%u canaux", (unsigned)v->zone_size);
	}
}

bool ab_widget_muted(void)
{
	return widget_mute;
}

void ab_widget_mute_set(bool muted)
{
	widget_mute = muted;
}

// The speaker silent (the volume's override at 0) while the widget's call plays and PTT is on A; given back after.
// Nothing asked before the first mute: the debug link's own override is left alone
void ab_widget_tick(const radio_view_t *v, const ui_state_t *s)
{
	static int8_t applied = -1;
	bool silent = false;
	if (widget_mute) {
#if CONFIG_DUAL_WATCH
		silent = s->dual.on && s->dual.sel == 0 && s->dual.rx == 1;
#endif
		silent = silent || (s->scanning && !ab_scan_ptt(s) && v->state == RS_RX);
	}
	int8_t want = silent ? 0 : -1;
	if (want != applied) {
		radio_req_volume_override(want);
		applied = want;
	}
}

bool ab_rx_on_a(const radio_view_t *v, const ui_state_t *s)
{
#if CONFIG_DMR
#if CONFIG_DUAL_WATCH
	if (s->dual.on && s->dual.rx == 1)
		return false;
#else
	(void)s;
#endif
	return v->state == RS_RX && v->ch.mode == RADIO_MODE_DMR && v->dmr.call.src != 0;
#else
	(void)v;
	(void)s;
	return false;
#endif
}

bool ab_off_mission(const radio_view_t *v)
{
	return v->ch.mode == RADIO_MODE_DMR && v->ch.contact == 0;
}

bool ab_priv_now(const radio_view_t *v)
{
#if CONFIG_DMR
	return v->ch.mode == RADIO_MODE_DMR && v->dmr.target_private && (v->temporary || v->dmr.target_manual);
#else
	(void)v;
	return false;
#endif
}

#define PRIV_BACK_MS	20000u	// a private call goes back to the group this long after its last exchange

// Every view: 20 s after the last private exchange, sent or heard, PTT goes back to the group (UX: DMR 2)
bool ab_priv_tick(const radio_view_t *v, uint32_t now_ms)
{
	static bool on;
	static uint32_t last;
	if (!ab_priv_now(v)) {
		on = false;
		return false;
	}
#if CONFIG_DMR
	bool exchange = v->state == RS_TX ||
		(v->state == RS_RX && v->dmr.call.src != 0 && v->dmr.call.src == v->dmr.target_id);
#else
	bool exchange = v->state == RS_TX;
#endif
	if (!on || exchange) {
		on = true;
		last = now_ms;
		return false;
	}
	if (now_ms - last < PRIV_BACK_MS)
		return false;
	on = false;
	radio_req_clear_temporary();
	ui_svc_talk_to(0, false, UI_TALK_DEFAULT);
	return true;
}

void ab_home_from_view(const radio_view_t *v, const ui_state_t *s, ab_home_t *m)
{
	memset(m, 0, sizeof *m);
	char on = 'A';
#if CONFIG_DUAL_WATCH
	if (s->dual.on) {
		// A is pane 0 on top, B pane 1 under it: the one PTT goes out on is expanded, the other compact
		m->has_b = true;
		if (s->dual.sel == 0) {
			card_main(v, &m->a, AB_CARD_A);
			card_other(&s->dual.pane[1], &m->b, AB_CARD_B);
		} else {
			card_other(&s->dual.pane[0], &m->a, AB_CARD_A);
			card_main(v, &m->b, AB_CARD_B);
			on = 'B';
		}
	} else
#endif
	{
		// A while the scan runs: A as it was before (the receiver is on the scan's channels)
		static ab_chan_card_t a_kept;
		static bool kept;
		if (!s->scanning || !kept) {
			card_main(v, &m->a, AB_CARD_A);
			if (!s->scanning) {
				a_kept = m->a;
				kept = true;
			}
		} else {
			m->a = a_kept;
			copy(m->a.state, sizeof m->a.state, "PTT");
			m->a.smeter = 0;
		}
	}
	// the GPS mark on the card the position to the command post goes on (ab_pos.h)
	m->a.gps = ab_pos_home_mark('A');
	if (m->has_b)
		m->b.gps = ab_pos_home_mark('B');
#if CONFIG_SCAN
	if (s->scanning && !m->has_b) {
		// the scan, under A: what it sweeps now and a sliding bar (a hit: its channel and frequency, RX, the
		// S-meter). PTT on it (▼ Prendre): its card large, A small
		m->has_b = true;
		bool hit = ab_scan_hit(v, s);
		ab_chan_card_t *c = &m->b;
		if (ab_scan_ptt(s)) {
			// A small: "GOLF · 438.250" and its last digits
			m->a.expanded = false;
			copy(m->a.state, sizeof m->a.state, "écoute");
			snprintf(m->a.line, sizeof m->a.line, "%.*s · %s", (int)(sizeof m->a.line - 16), m->a.big, m->a.freq);
			if (hit) {
				card_main(v, c, AB_CARD_SCAN);
				copy(c->state, sizeof c->state, "RX");
			} else {
				memset(c, 0, sizeof *c);
				c->kind = AB_CARD_SCAN;
				c->expanded = true;
				copy(c->state, sizeof c->state, "PTT");
				freq(v->ch.rx_hz, c->big, sizeof c->big, c->freq_sub);
				c->freq_sub[0] = '\0';
				copy(c->freq, sizeof c->freq, "balayage");
				snprintf(c->tag2, sizeof c->tag2, "POWER %s", ui_power_name(v->power, v->ch.tx_hz));
				upper(c->tag2);
				c->sweep = true;
				c->sweep_pos = (uint8_t)(s->now_ms / 40u % 78u);
			}
			if (!hit) {
				scan_label(v, s, c);
			} else {
				char to[sizeof c->to];
				copy(to, sizeof to, c->to);	// the hit's own line (CTCSS) stays
				scan_label(v, s, c);
				copy(c->to, sizeof c->to, to);
			}
		} else {
			memset(c, 0, sizeof *c);
			c->kind = AB_CARD_SCAN;
			scan_label(v, s, c);
			c->to[0] = '\0';
			if (hit) {
				char f[12];
				freq(v->ch.rx_hz, f, sizeof f, c->freq_sub);
				// a band scan's stop has no channel name: TROUVE, as the simulator
				snprintf(c->line, sizeof c->line, "%.*s · %s", (int)(sizeof c->line - 16),
					 v->ch.name[0] != '\0' ? v->ch.name : "TROUVE", f);
				copy(c->state, sizeof c->state, "RX");
				c->smeter = meter(v->rssi_dbm);
			} else {
				freq(v->ch.rx_hz, c->line, sizeof c->line, c->freq_sub);
				c->sweep = true;
				c->sweep_pos = (uint8_t)(s->now_ms / 40u % 78u);
			}
		}
	}
#endif
	// nothing under A: B's place says how to add B or the scan (OK opens Sous A)
	m->add_slot = !m->has_b;
	// the team card, always: the 3 nearest players heard with a position (ab_team.h), "Aucune position" without one
	ab_team_mate_t p;
	uint8_t max = 3;
	for (uint8_t i = 0; m->team_n < max && ab_team_get(i, &p) && p.has_pos; i++) {
		ab_mate_t *t = &m->team[m->team_n++];
		ab_team_name(&p, t->name, sizeof t->name);
		char d[12];
		ab_team_dist(&p, d, sizeof d);
		snprintf(t->where, sizeof t->where, "%s %s", d, ab_team_dir(&p));
	}
	m->has_team = true;
	if (m->team_n > 0)
		snprintf(m->team_note, sizeof m->team_note, "%u plus proche%s", (unsigned)m->team_n,
			 m->team_n > 1 ? "s" : "");
	if (s->unread > 0) {
		// the newest message not read yet, in green in the card it came in on (+N the others there); B's only when
		// B's card is the dual watch's
		uint8_t n_on[2] = { 0, 0 };
		for (uint16_t i = 0, n = ui_svc_msg_count(); i < n; i++) {
			static ui_msg_t msg;
			if (!ui_svc_msg_get(i, &msg) || !msg.unread || msg.sent)
				continue;
			uint8_t k = m->has_b && m->b.kind == AB_CARD_B && ab_msg_card_of(&msg) == 'B' ? 1 : 0;
			ab_chan_card_t *c = k ? &m->b : &m->a;
			if (n_on[k]++ == 0)
				copy(c->msg, sizeof c->msg, msg.text);
		}
		if (n_on[0] + n_on[1] == 0)
			n_on[0] = (uint8_t)(s->unread > 255 ? 255 : s->unread);	// APRS ones: A's count only
		m->a.msg_more = (uint8_t)(n_on[0] > 1 ? (n_on[0] - 1 > 9 ? 9 : n_on[0] - 1) : 0);
		m->b.msg_more = (uint8_t)(n_on[1] > 1 ? (n_on[1] - 1 > 9 ? 9 : n_on[1] - 1) : 0);
	}
	// The bar, as the simulator's home() chooses it
	bool hit = ab_scan_hit(v, s), b_rx = false;
#if CONFIG_DUAL_WATCH
	b_rx = s->dual.on && s->dual.sel == 0 && s->dual.pane[1].rx;
#endif
	copy(m->bar_left_key, sizeof m->bar_left_key, "P1");
	if (s->unread > 0) {
		// a message not read yet: P1 reads it, the back key marks everything read
		copy(m->bar_left, sizeof m->bar_left, "Lire");
		copy(m->bar_right_key, sizeof m->bar_right_key, "⌂");
		copy(m->bar_right, sizeof m->bar_right, "Marquer lu");
	} else if (s->locked) {
		copy(m->bar_left_key, sizeof m->bar_left_key, "#");
		copy(m->bar_left, sizeof m->bar_left, "Maintenir : deverr.");
	} else if (hit && !ab_scan_ptt(s)) {
		// the scan stopped on a signal: P1 notes it, Down takes PTT there
		copy(m->bar_left, sizeof m->bar_left, "Noter");
		copy(m->bar_right_key, sizeof m->bar_right_key, "▼");
		copy(m->bar_right, sizeof m->bar_right, "Prendre");
	} else if (b_rx) {
		// B heard while PTT is on A: * cuts its sound, Down goes to B
		copy(m->bar_left_key, sizeof m->bar_left_key, "*");
		copy(m->bar_left, sizeof m->bar_left, "Couper");
		copy(m->bar_right_key, sizeof m->bar_right_key, "▼");
		copy(m->bar_right, sizeof m->bar_right, "Vers B");
	} else {
		bool on_scan = ab_scan_ptt(s);
		copy(m->bar_left, sizeof m->bar_left, on_scan ? (hit ? "Noter" : "Liste") : "Réglages");
		m->bar_left_card = on_scan ? 0 : on;
		copy(m->bar_right_key, sizeof m->bar_right_key, "P2");
		copy(m->bar_right, sizeof m->bar_right, "Menu");
	}
}

bool ab_scan_hit(const radio_view_t *v, const ui_state_t *s)
{
	return s->scanning && (v->state == RS_RX || v->scan_phase == SCAN_PH_HOLD);
}

#if CONFIG_DMR
#if CONFIG_DMR_GPS
// Bearing to the 8 points of the compass, French initials (O for west)
static const char *compass(uint16_t deg)
{
	static const char *const pts[8] = { "N", "NE", "E", "SE", "S", "SO", "O", "NO" };
	return pts[((deg + 22u) % 360u) / 45u];
}
#endif

static uint32_t rx_since;		// when the call on the receive screen came up
#endif
static uint32_t rx_src;			// the call on the receive screen

bool ab_call_from_view(const radio_view_t *v, const ui_state_t *s, ab_call_t *c)
{
	if (v->state != RS_RX)
		rx_src = 0;		// the next call, even from the same caller, starts its own time
	memset(c, 0, sizeof *c);
	c->card = 'A';
#if CONFIG_DUAL_WATCH
	if (s->dual.on && s->dual.sel)
		c->card = 'B';
#endif
	copy(c->list, sizeof c->list, v->vfo ? "VFO" : v->zone_name);
	if (ab_scan_ptt(s))
		c->card = 'S';		// PTT on the scan's channel
	if (v->state == RS_TX) {
		// emission(): who PTT talks to, the channel's frequency and power, the time-out
		ab_chan_card_t m;
		card_main(v, &m, AB_CARD_A);
		c->seconds = (uint16_t)(v->tx_elapsed_ms / 1000u);
		copy(c->big, sizeof c->big, m.big);
#if CONFIG_DMR
		c->arrow = v->ch.mode == RADIO_MODE_DMR && !ab_off_mission(v);
#endif
		c->amber = m.amber;
		copy(c->to_em, sizeof c->to_em, m.to_em);
		copy(c->to, sizeof c->to, m.to);
		copy(c->tag1, sizeof c->tag1, m.freq);
		copy(c->tag1_sub, sizeof c->tag1_sub, m.freq_sub);
		copy(c->tag2, sizeof c->tag2, m.tag2);
		copy(c->meter, sizeof c->meter, "Micro");
		// always shown, as the simulator: "sur 2:00" when no TOT is set
		snprintf(c->tot, sizeof c->tot, "sur %u:%02u", v->tot_s > 0 ? v->tot_s / 60u : 2u,
			 v->tot_s > 0 ? v->tot_s % 60u : 0u);
		copy(c->key1, sizeof c->key1, "PTT");
		copy(c->act1, sizeof c->act1, "Relâcher pour arrêter");
		return true;
	}
#if CONFIG_DMR
	if (v->state == RS_RX && v->ch.mode == RADIO_MODE_DMR && v->dmr.call.src != 0) {
		// reception(): who talks, how far, to whom, the signal
		const radio_dmr_call_t *k = &v->dmr.call;
		c->rx = true;
		// the call's own duration is set when it ends: the time since this screen saw it start
		if (k->src != rx_src) {
			rx_src = k->src;
			rx_since = s->now_ms;
		}
		c->seconds = (uint16_t)((s->now_ms - rx_since) / 1000u);
		if (k->src_name[0])
			copy(c->big, sizeof c->big, k->src_name);
		else
			snprintf(c->big, sizeof c->big, "ID %lu", (unsigned long)k->src);
		upper(c->big);
		c->arrow = true;
		c->tags_first = true;
#if CONFIG_DMR_GPS
		if (k->gps_valid && k->gps_range)
			snprintf(c->tag1, sizeof c->tag1, "%lu m %s", (unsigned long)k->gps_dist_m, compass(k->gps_bearing));
#endif
		// the role the caller sent with a position (CoT), in a box before the distance
		int role = ab_team_role(k->src);
		if (role >= 0 && role < AB_ROLES)
			copy(c->tag_role, sizeof c->tag_role, ab_roles[role].tag);
		copy(c->to_em, sizeof c->to_em, "parle à");
		if (!k->group)
			copy(c->to, sizeof c->to, " vous seul");
		else if (k->dst_name[0])
			snprintf(c->to, sizeof c->to, " %s", k->dst_name);
		else
			snprintf(c->to, sizeof c->to, " TG %lu", (unsigned long)k->dst);
		copy(c->meter, sizeof c->meter, "Signal");
		c->lit = meter(v->dmr.rssi_dbm);
		copy(c->key1, sizeof c->key1, "PTT");
		copy(c->act1, sizeof c->act1, "Répondre");
		if (ab_rx_on_a(v, s)) {
			// SK1 calls the caller alone: his name as heard, not in capitals
			copy(c->key2, sizeof c->key2, "SK1");
			if (k->src_name[0])
				snprintf(c->act2, sizeof c->act2, "%.*s seul", (int)(sizeof c->act2 - 6), k->src_name);
			else
				snprintf(c->act2, sizeof c->act2, "ID %lu seul", (unsigned long)k->src);
		}
		return true;
	}
#endif
	return false;
}
