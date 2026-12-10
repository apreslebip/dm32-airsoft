// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Home's model (ab_home.h) from the radio's view and the UI's state: what the simulator's home() shows, with the
// radio's own data in place of the simulator's examples
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "ab_call.h"
#include "ab_home_radio.h"
#include "ab_pos.h"
#include "ab_team.h"
#include "ui_svc.h"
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
	if (v->ch.mode == RADIO_MODE_DMR) {
		bool named = v->dmr.target_name[0] != '\0';
		if (named)
			copy(c->big, sizeof c->big, v->dmr.target_name);
		else
			snprintf(c->big, sizeof c->big, "%s %lu", v->dmr.target_private ? "ID" : "TG",
				 (unsigned long)v->dmr.target_id);
		upper(c->big);
		copy(c->to_em, sizeof c->to_em, v->dmr.target_private ? "Privé" : "Groupe");
		snprintf(c->to, sizeof c->to, " · %s %lu", v->dmr.target_private ? "ID" : "TG",
			 (unsigned long)v->dmr.target_id);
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
	snprintf(c->line, sizeof c->line, "%.*s · %s", (int)(sizeof c->line - 16), p->name, f);
	c->smeter = p->rx ? meter(p->rssi_dbm) : 0;
}
#endif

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
		card_main(v, &m->a, AB_CARD_A);
	// the GPS mark on the card the position to the command post goes on (ab_pos.h)
	m->a.gps = ab_pos_home_mark('A');
	if (m->has_b)
		m->b.gps = ab_pos_home_mark('B');
#if CONFIG_SCAN
	if (s->scanning && !m->has_b) {
		// the scan, under A: what it sweeps now and a sliding bar (a hit: RX, the S-meter)
		m->has_b = true;
		ab_chan_card_t *c = &m->b;
		memset(c, 0, sizeof *c);
		c->kind = AB_CARD_SCAN;
		snprintf(c->list, sizeof c->list, "Scan · %s", v->zone_name);
		freq(v->ch.rx_hz, c->line, sizeof c->line, c->freq_sub);
		if (v->state == RS_RX) {
			copy(c->state, sizeof c->state, "RX");
			c->smeter = meter(v->rssi_dbm);
		} else {
			c->sweep = true;
			c->sweep_pos = (uint8_t)(s->now_ms / 40u % 78u);
		}
	}
#endif
	// the team card: the nearest players heard with a position (ab_team.h), 3 under a B or scan card, else 4; none
	// heard with one: no card
	ab_team_mate_t p;
	uint8_t max = m->has_b ? 3 : AB_TEAM_MAX;
	for (uint8_t i = 0; m->team_n < max && ab_team_get(i, &p) && p.has_pos; i++) {
		ab_mate_t *t = &m->team[m->team_n++];
		ab_team_name(&p, t->name, sizeof t->name);
		char d[12];
		ab_team_dist(&p, d, sizeof d);
		snprintf(t->where, sizeof t->where, "%s %s", d, ab_team_dir(&p));
	}
	m->has_team = m->team_n > 0;
	if (m->has_team)
		snprintf(m->team_note, sizeof m->team_note, "%u plus proche%s", (unsigned)m->team_n,
			 m->team_n > 1 ? "s" : "");
	if (s->unread > 0) {
		// the newest message not read yet, in green in A's card (+N the others)
		for (uint16_t i = 0, n = ui_svc_msg_count(); i < n; i++) {
			ui_msg_t msg;
			if (ui_svc_msg_get(i, &msg) && msg.unread) {
				copy(m->a.msg, sizeof m->a.msg, msg.text);
				break;
			}
		}
		m->a.msg_more = (uint8_t)(s->unread > 1 ? (s->unread - 1 > 9 ? 9 : s->unread - 1) : 0);
	}
	copy(m->bar_left_key, sizeof m->bar_left_key, "P1");
	if (s->unread > 0) {
		// a message not read yet: P1 reads it, the back key marks everything read
		copy(m->bar_left, sizeof m->bar_left, "Lire");
		copy(m->bar_right_key, sizeof m->bar_right_key, "⌂");
		copy(m->bar_right, sizeof m->bar_right, "Marquer lu");
	} else if (s->locked) {
		copy(m->bar_left_key, sizeof m->bar_left_key, "#");
		copy(m->bar_left, sizeof m->bar_left, "Maintenir : deverr.");
	} else if (ab_scan_hit(v, s)) {
		// the scan stopped on a signal: P1 notes it, * skips it
		copy(m->bar_left, sizeof m->bar_left, "Noter");
		copy(m->bar_right_key, sizeof m->bar_right_key, "*");
		copy(m->bar_right, sizeof m->bar_right, "Ignorer");
	} else {
		copy(m->bar_left, sizeof m->bar_left, s->scanning ? "Liste" : "Réglages");
		m->bar_left_card = s->scanning ? 0 : on;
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
#else
	(void)s;
#endif
	copy(c->list, sizeof c->list, v->vfo ? "VFO" : v->zone_name);
	if (v->state == RS_TX) {
		// emission(): who PTT talks to, the channel's frequency and power, the time-out
		ab_chan_card_t m;
		card_main(v, &m, AB_CARD_A);
		c->seconds = (uint16_t)(v->tx_elapsed_ms / 1000u);
		copy(c->big, sizeof c->big, m.big);
#if CONFIG_DMR
		c->arrow = v->ch.mode == RADIO_MODE_DMR;
#endif
		copy(c->to_em, sizeof c->to_em, m.to_em);
		copy(c->to, sizeof c->to, m.to);
		copy(c->tag1, sizeof c->tag1, m.freq);
		copy(c->tag1_sub, sizeof c->tag1_sub, m.freq_sub);
		copy(c->tag2, sizeof c->tag2, m.tag2);
		copy(c->meter, sizeof c->meter, "Micro");
		if (v->tot_s > 0)
			snprintf(c->tot, sizeof c->tot, "sur %u:%02u", v->tot_s / 60u, v->tot_s % 60u);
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
		return true;
	}
#endif
	return false;
}
