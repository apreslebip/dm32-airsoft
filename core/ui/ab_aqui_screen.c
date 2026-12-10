// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// A qui on the radio: who DMR voice goes to, from what the radio has (as the Talk to picker gathers it): the
// channel's default contact, the last caller, then the channel's RX group list, each tagged GRP or SEUL; a player the
// team has a position for shows how far. "actuel" marks the target in force. The radio has no roles nor group sizes
// (the mission brings them in the simulator): the second line says why the row is there, else its number.
// Up / Down or the knob move (the rows scroll past five), OK talks to the row's target until the channel changes and
// returns Home, Back returns. An FM channel has none: "Aucun contact"
#include <stdio.h>
#include <string.h>
#include "ab_pickers.h"
#include "ab_team.h"
#include "codeplug/codeplug.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define SHOWN		5
#define TARGETS		12

typedef struct {
	uint32_t id;
	bool group;
	char name[CODEPLUG_NAME_LEN + 1];
	const char *why;	// the second line's start: "par défaut", "dernier appel", ""
} target_t;

static target_t tg[TARGETS];
static uint8_t n_tg, sel;

#if CONFIG_DMR
static void add(uint32_t id, bool group, const char *name, const char *why)
{
	if (n_tg >= TARGETS || id == 0)
		return;
	for (uint8_t i = 0; i < n_tg; i++)
		if (tg[i].id == id && tg[i].group == group)
			return;
	tg[n_tg].id = id;
	tg[n_tg].group = group;
	snprintf(tg[n_tg].name, sizeof tg[n_tg].name, "%s", name);
	tg[n_tg].why = why;
	n_tg++;
}
#endif

static void gather(void)
{
	n_tg = 0;
#if CONFIG_DMR
	const radio_view_t *v = ui_view();
	static contact_t c;
	static listen_list_t l;
	if (v->ch.mode != RADIO_MODE_DMR)
		return;
	uint16_t def = codeplug_channel_talk_contact(&v->ch);
	if (def && codeplug_contact(def, &c))
		add(c.id, c.type != CONTACT_PRIVATE, c.name, "par défaut");
	if (v->dmr.last_ms != 0 && v->dmr.last.src != 0) {
		if (v->dmr.last.group)
			add(v->dmr.last.dst, true, v->dmr.last.dst_name, "dernier appel");
		else
			add(v->dmr.last.src, false, v->dmr.last.src_name, "dernier appel");
	}
	if (v->ch.listen_list && codeplug_listen_list(v->ch.listen_list, &l))
		for (uint8_t i = 0; i < l.count; i++)
			if (codeplug_contact(l.contacts[i], &c))
				add(c.id, c.type != CONTACT_PRIVATE, c.name, "");
#endif
}

static bool current(const target_t *t)
{
#if CONFIG_DMR
	const radio_view_t *v = ui_view();
	return v->dmr.target_id == t->id && v->dmr.target_private == !t->group;
#else
	(void)t;
	return false;
#endif
}

// A target's name, else its number: "TG 91", "ID 2080001"
static void label(const target_t *t, char *d, size_t n)
{
	if (t->name[0])
		snprintf(d, n, "%s", t->name);
	else
		snprintf(d, n, "%s %lu", t->group ? "TG" : "ID", (unsigned long)t->id);
}

static void draw(void)
{
	static ab_pk_rows_t m;
	static char cur[40];
	memset(&m, 0, sizeof m);
	gather();
	if (sel >= n_tg)
		sel = 0;
	uint8_t first = sel >= SHOWN ? (uint8_t)(sel - SHOWN + 1u) : 0u;
	for (uint8_t i = first; i < n_tg && m.n < SHOWN; i++) {
		ab_pk_row_t *r = &m.r[m.n];
		if (i == sel)
			m.sel = m.n;
		m.n++;
		const target_t *t = &tg[i];
		snprintf(r->tag, sizeof r->tag, "%s", t->group ? "GRP" : "SEUL");
		label(t, r->name, sizeof r->name);
		if (t->why[0])
			snprintf(r->sub, sizeof r->sub, "%s", t->why);
		else
			snprintf(r->sub, sizeof r->sub, "%s %lu", t->group ? "TG" : "ID", (unsigned long)t->id);
		ab_team_mate_t mate;
		if (current(t)) {
			snprintf(r->right, sizeof r->right, "actuel");
			r->cur = true;
		} else if (!t->group && ab_team_find(t->id, &mate) && mate.has_pos) {
			// a player: how far, as the team shows it ("80 m O")
			char d[16];
			ab_team_dist(&mate, d, sizeof d);
			snprintf(r->right, sizeof r->right, "%s %s", d, ab_team_dir(&mate));
		}
	}
	m.total = n_tg;
	cur[0] = '\0';
#if CONFIG_DMR
	const radio_view_t *v = ui_view();
	if (v->ch.mode != RADIO_MODE_DMR)
		snprintf(cur, sizeof cur, "canal FM");
	else if (v->dmr.target_name[0])
		snprintf(cur, sizeof cur, "%s", v->dmr.target_name);
	else if (v->dmr.target_id)
		snprintf(cur, sizeof cur, "%s %lu", v->dmr.target_private ? "ID" : "TG", (unsigned long)v->dmr.target_id);
	else
		snprintf(cur, sizeof cur, "aucun");
#else
	snprintf(cur, sizeof cur, "canal FM");
#endif
	ab_aqui_draw(&m, cur);
}

static void enter(void)
{
	gather();
	sel = 0;
	for (uint8_t i = 0; i < n_tg; i++)
		if (current(&tg[i]))
			sel = i;
}

static void pick(void)
{
	static char msg[64];
	char name[32];
	gather();
	if (sel >= n_tg)
		return;
	const target_t *t = &tg[sel];
	if (!ui_svc_talk_to(t->id, !t->group, UI_TALK_TEMPORARY)) {
		ui_toast("Pas encore sur la radio");
		return;
	}
	label(t, name, sizeof name);
	snprintf(msg, sizeof msg, "Parler à : %s%s", name, t->group ? "" : " seul");
	ui_go_home();
	ui_toast(msg);
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
	case ACT_ENC_STEP: {
		bool down = ev->action == ACT_ENC_STEP ? ev->value > 0 : ev->action == ACT_NAV_DOWN;
		if ((press || ev->action == ACT_ENC_STEP) && n_tg)
			sel = (uint8_t)((sel + (down ? 1u : n_tg - 1u)) % n_tg);
		return true;
	}
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS)
			pick();
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_APPS, 0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_aqui_screen = {
	.name = "ab-aqui", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
