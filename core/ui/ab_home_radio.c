// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Home's model (ab_home.h) from the radio's view and the UI's state: what the simulator's home() shows, with the
// radio's own data in place of the simulator's examples
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include "ab_home_radio.h"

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
	copy(m->bar_left_key, sizeof m->bar_left_key, "P1");
	if (s->unread > 0) {
		// a message not read yet: P1 reads it, the back key marks everything read
		copy(m->bar_left, sizeof m->bar_left, "Lire");
		copy(m->bar_right_key, sizeof m->bar_right_key, "⌂");
		copy(m->bar_right, sizeof m->bar_right, "Marquer lu");
	} else {
		copy(m->bar_left, sizeof m->bar_left, "Réglages");
		m->bar_left_card = on;
		copy(m->bar_right_key, sizeof m->bar_right_key, "P2");
		copy(m->bar_right, sizeof m->bar_right, "Menu");
	}
}
