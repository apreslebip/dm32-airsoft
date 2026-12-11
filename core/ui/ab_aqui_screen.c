// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// A qui on the radio: who DMR voice goes to, as the simulator lists it (aquiItems): the groups (the channel's default
// contact, then its RX group list), the last caller, then the players whose position the team knows, nearest first,
// tagged GRP or SEUL. "actuel" marks the target in force; a player shows how far. The radio has no group sizes (the
// mission brings them in the simulator): a group's second line says why it is there, else its number; a player's
// says the role they sent (ab_team.h), else their ID.
// Up / Down or the knob move (the rows scroll past five), OK talks to the row's target until the channel changes and
// returns Home, PTT talks to the row right away (ui_app.c's focus target) and keeps it as OK does (ab_aqui_keep), Home
// following when it ends, Back returns. An FM channel has none. Home's knob steps through the same list (ab_aqui_step)
#include <stdio.h>
#include <string.h>
#include "ab_aqui.h"
#include "ab_ident.h"
#include "ab_pickers.h"
#include "ab_team.h"
#include "codeplug/codeplug.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define SHOWN		5
#define TARGETS		16

typedef struct {
	uint32_t id;
	bool group;
	bool def;		// the channel's own contact
	char name[CODEPLUG_NAME_LEN + 1];
	char why[24];		// the second line: "Médic · dernier appel", "Médic", "" (its number)
} target_t;

static target_t tg[TARGETS];
static uint8_t n_tg, sel;

#if CONFIG_DMR
static target_t *add(uint32_t id, bool group, const char *name, const char *why)
{
	if (n_tg >= TARGETS || id == 0)
		return NULL;
	for (uint8_t i = 0; i < n_tg; i++)
		if (tg[i].id == id && tg[i].group == group)
			return NULL;
	target_t *t = &tg[n_tg++];
	memset(t, 0, sizeof *t);
	t->id = id;
	t->group = group;
	snprintf(t->name, sizeof t->name, "%s", name);
	snprintf(t->why, sizeof t->why, "%s", why);
	return t;
}

// A player's role as a list's second line says it ("Médic"), "" none heard
static const char *role_brief(uint32_t id)
{
	int r = ab_team_role(id);
	return r >= 0 && r < AB_ROLES ? ab_roles[r].brief : "";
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
	// the groups: the channel's own contact, then its RX group list
	uint16_t def = codeplug_channel_talk_contact(&v->ch);
	if (def && codeplug_contact(def, &c)) {
		target_t *t = add(c.id, c.type != CONTACT_PRIVATE, c.name, "");
		if (t != NULL)
			t->def = true;
	}
	if (v->ch.listen_list && codeplug_listen_list(v->ch.listen_list, &l))
		for (uint8_t i = 0; i < l.count; i++)
			if (codeplug_contact(l.contacts[i], &c))
				add(c.id, c.type != CONTACT_PRIVATE, c.name, "");
	// the last caller, alone
	if (v->dmr.last_ms != 0 && v->dmr.last.src != 0 && v->dmr.last.src != v->dmr.own_id) {
		char why[24];
		const char *r = role_brief(v->dmr.last.src);
		snprintf(why, sizeof why, "%s%sdernier appel", r, r[0] ? " · " : "");
		add(v->dmr.last.src, false, v->dmr.last.src_name, why);
	}
	// the players with a position, nearest first
	ab_team_mate_t p;
	for (uint8_t i = 0; ab_team_get(i, &p) && p.has_pos; i++) {
		add(p.id, false, p.name, role_brief(p.id));
	}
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
		if (t->group && current(t)) {		// "actuel" marks a group only; a player keeps his distance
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
	bool dflt = false;		// the sub-title's right: "par défaut" when the channel's own group is the target
	for (uint8_t i = 0; i < n_tg; i++)
		dflt = dflt || (tg[i].def && current(&tg[i]));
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
	ab_aqui_draw(&m, cur, dflt);
}

// PTT talks to the row selected (ui_app.c's focus target)
static void focus(void)
{
	ui_frame()->focus = sel;
	ui_focus_changed();
}

static void enter(void)
{
	gather();
	sel = 0;
	for (uint8_t i = 0; i < n_tg; i++)
		if (current(&tg[i]))
			sel = i;
	ui_frame()->focus = sel;	// ui_push hands it to the radio after enter
}

// The target t taken: the channel's own contact back to its default, any other until the channel changes
static bool take(const target_t *t)
{
	if (t->def)
		return ui_svc_talk_to(0, !t->group, UI_TALK_DEFAULT);
	return ui_svc_talk_to(t->id, !t->group, UI_TALK_TEMPORARY);
}

static void pick(void)
{
	static char msg[64];
	char name[32];
	gather();
	if (sel >= n_tg)
		return;
	const target_t *t = &tg[sel];
	if (!take(t)) {
		ui_toast("Destinataire refusé par la radio");
		return;
	}
	label(t, name, sizeof name);
	snprintf(msg, sizeof msg, "Parler à : %s%s", name, t->group ? "" : " seul");
	ui_go_home();
	ui_toast(msg);
}

void ab_aqui_keep(void)
{
	gather();
	if (sel < n_tg)
		(void)take(&tg[sel]);
}

bool ab_aqui_step(int dir)
{
	gather();
	if (n_tg < 2 || dir == 0)
		return false;
	uint8_t cur = 0;
	for (uint8_t i = 0; i < n_tg; i++)
		if (current(&tg[i]))
			cur = i;
	uint8_t next = (uint8_t)((cur + (dir > 0 ? 1u : n_tg - 1u)) % n_tg);
	return take(&tg[next]);
}

static uint16_t count(void)
{
	gather();
	return n_tg;
}

static bool target(uint16_t i, ui_target_t *t)
{
	if (i >= n_tg)
		return false;
	memset(t, 0, sizeof *t);
	t->id = tg[i].id;
	t->group = tg[i].group;
	label(&tg[i], t->name, sizeof t->name);
	return true;
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
	case ACT_ENC_STEP: {
		bool down = ev->action == ACT_ENC_STEP ? ev->value > 0 : ev->action == ACT_NAV_DOWN;
		if ((press || ev->action == ACT_ENC_STEP) && n_tg) {
			sel = (uint8_t)((sel + (down ? 1u : n_tg - 1u)) % n_tg);
			focus();
		}
		return true;
	}
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS)
			pick();
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_aqui_screen = {
	.name = "ab-aqui", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
	.count = count, .target = target,
};
