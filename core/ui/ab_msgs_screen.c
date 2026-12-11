// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Messages on the radio: the text messages received (the radio's inbox) and those sent from Texte, newest first, four
// rows at a time; a message to one player whose delivery came back says "Remis" by its age. Up / Down move (a
// received message is marked read when selected), * erases the selected one (held: all), Back returns, P2 the apps
#include <stdio.h>
#include <string.h>
#include "ab_home_radio.h"
#include "ab_msg.h"
#include "hal_time.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define LIST_MAX	(32 + AB_SENT_MAX)

typedef struct {
	bool in;
	uint16_t i;		// in the inbox, or in the sent ones
	uint32_t age_ms;
} ref_t;

static ref_t list[LIST_MAX];
static uint8_t list_n, sel;

// Both lists merged by age, newest first
static void build(void)
{
	static ui_msg_t msg;
	uint16_t n = ui_svc_msg_count();
	uint32_t now = hal_millis();
	list_n = 0;
	for (uint16_t i = 0; i < n && list_n < LIST_MAX; i++)
		if (ui_svc_msg_get(i, &msg))
			list[list_n++] = (ref_t){ true, i, msg.age_ms };
	for (uint8_t i = 0; i < ab_msg_sent_count() && list_n < LIST_MAX; i++)
		list[list_n++] = (ref_t){ false, i, now - ab_msg_sent(i)->ms };
	for (uint8_t a = 1; a < list_n; a++)
		for (uint8_t b = a; b > 0 && list[b].age_ms < list[b - 1].age_ms; b--) {
			ref_t t = list[b];
			list[b] = list[b - 1];
			list[b - 1] = t;
		}
	if (sel >= list_n)
		sel = list_n > 0 ? (uint8_t)(list_n - 1u) : 0;
}

// s cut to fit n bytes (a received message may be longer than a row keeps)
static void cpy(char *d, size_t n, const char *s)
{
	size_t l = strlen(s);
	if (l >= n)
		l = n - 1;
	memcpy(d, s, l);
	d[l] = '\0';
}

static void age(char *out, size_t n, uint32_t ms)
{
	uint32_t min = ms / 60000u;
	if (min < 60)
		snprintf(out, n, "%lu min", (unsigned long)min);
	else
		snprintf(out, n, "%lu h", (unsigned long)(min / 60u));
}

// The card each received message came in on: the inbox doesn't keep it, so it is noted when the message arrives, by
// its sender and text (the inbox's order changes as messages come and go). Notes for messages gone are reused
#define CARDS_MAX	16
static struct { uint32_t src, hash; char card; } cards[CARDS_MAX];
static uint8_t cards_next;
static uint16_t seen_n;

static uint32_t text_hash(const char *t)
{
	uint32_t h = 2166136261u;
	for (; *t; t++)
		h = (h ^ (uint8_t)*t) * 16777619u;
	return h;
}

char ab_msg_card_of(const ui_msg_t *msg)
{
	uint32_t hsh = text_hash(msg->text);
	for (int i = 0; i < CARDS_MAX; i++)
		if (cards[i].card && cards[i].src == msg->src && cards[i].hash == hsh)
			return cards[i].card;
	return 'A';
}

void ab_msg_cards_tick(void)
{
	uint16_t n = ui_svc_msg_count();
	if (n <= seen_n) {
		seen_n = n;
		return;
	}
	char card = 'A';
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on)
		card = (ui_st.dual.rx != UI_DUAL_NONE ? ui_st.dual.rx : ui_st.dual.sel) ? 'B' : 'A';
#endif
	// the unread ones not noted yet are the new ones
	for (uint16_t i = 0; i < n; i++) {
		static ui_msg_t msg;
		if (!ui_svc_msg_get(i, &msg) || msg.sent || !msg.unread)
			continue;
		uint32_t hsh = text_hash(msg.text);
		bool known = false;
		for (int k = 0; k < CARDS_MAX && !known; k++)
			known = cards[k].card && cards[k].src == msg.src && cards[k].hash == hsh;
		if (known)
			continue;
		cards[cards_next].src = msg.src;
		cards[cards_next].hash = hsh;
		cards[cards_next].card = card;
		cards_next = (uint8_t)((cards_next + 1u) % CARDS_MAX);
	}
	seen_n = n;
}

static void draw(void)
{
	static ab_msgs_t m;
	static ui_msg_t msg;
	build();
	memset(&m, 0, sizeof m);
	strcpy(m.del_key, "*");
	// as the simulator's WIN(): the selected row stays in the four shown
	int first = sel - AB_MSGS_ROWS + 1;
	if (first > list_n - AB_MSGS_ROWS)
		first = list_n - AB_MSGS_ROWS;
	if (first < 0)
		first = 0;
	for (int r = first; r < list_n && m.n < AB_MSGS_ROWS; r++) {
		ab_msg_row_t *row = &m.row[m.n];
		const ref_t *e = &list[r];
		row->in = e->in;
		if (e->in) {
			if (!ui_svc_msg_get(e->i, &msg))
				continue;
			if (msg.name[0])
				snprintf(row->name, sizeof row->name, "%s", msg.name);
			else
				snprintf(row->name, sizeof row->name, "%lu", (unsigned long)msg.src);
			cpy(row->text, sizeof row->text, msg.text);
			row->card = ab_msg_card_of(&msg);
			if (r == sel && msg.unread)
				ui_svc_msg_read(e->i);
		} else {
			const ab_sent_t *s = ab_msg_sent((uint8_t)e->i);
			row->card = s->card;
			snprintf(row->name, sizeof row->name, "%s", s->name);
			snprintf(row->text, sizeof row->text, "%s", s->text);
		}
		age(row->age, sizeof row->age, e->age_ms);
		if (!e->in && ab_msg_sent((uint8_t)e->i)->delivered) {
			// the simulator's "Remis": a message to one player, its delivery confirmed, shows no age
			snprintf(row->age, sizeof row->age, "Remis");
		}
		if (r == sel)
			m.sel = m.n;
		m.n++;
	}
	ab_msgs_draw(&m);
}

static bool from_texte;

static void enter(void)
{
	sel = 0;
	from_texte = ab_msgs_from_texte;	// opened from Texte: Back goes to "Ecrire un message"
	ab_msgs_from_texte = false;
}

static void erase_all(void)
{
	for (uint16_t n = ui_svc_msg_count(); n > 0; n--)
		(void)ui_svc_msg_delete((uint16_t)(n - 1u));
	ab_msg_sent_clear();
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	build();
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press && list_n > 0)
			sel = (uint8_t)((sel + (ev->action == ACT_NAV_DOWN ? 1u : list_n - 1u)) % list_n);
		return true;
	case ACT_ENC_STEP:
		if (list_n > 0)
			sel = (uint8_t)((sel + (ev->value > 0 ? 1u : list_n - 1u)) % list_n);
		return true;
	case ACT_QUICK:
		if (ev->gesture == GESTURE_LONG) {
			erase_all();
			sel = 0;
			ui_toast("Tous les messages effacés");
		} else if (ev->gesture == GESTURE_PRESS) {
			if (list_n > 0 && list[sel].in)
				(void)ui_svc_msg_delete(list[sel].i);
			else if (list_n > 0)
				ab_msg_sent_delete((uint8_t)list[sel].i);
			sel = 0;			// an empty list says it too, as the simulator
			ui_toast("Message effacé");
		}
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(0);
		return true;
	case ACT_BACK:
		if (ev->gesture == GESTURE_PRESS && from_texte)
			ab_texte_select(AB_QUICK_N);	// the simulator's go('texte', 4); the return itself is the default
		return false;
	default:
		return false;
	}
}

const ui_scr_def_t ab_msgs_screen = {
	.name = "ab-msgs", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
