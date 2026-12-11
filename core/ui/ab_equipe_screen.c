// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Equipe and Fiche on the radio: the players heard on the air (ab_team.h), those with a position first, nearest
// first, an old position dimmed; the role each sent with their position in front of their name. Up / Down
// move, OK opens the Fiche, PTT talks to the player focused (privately, once), P2 opens the apps, Back returns. The
// Fiche adds the last message received from the player; # or P1 opens Texte with the player as the destination
#include <stdio.h>
#include <string.h>
#include "ab_equipe.h"
#include "ab_ident.h"
#include "ab_msg.h"
#include "ab_team.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

static uint8_t sel;
static uint32_t fiche_id;	// the player the Fiche shows

static void row(const ab_team_mate_t *p, ab_mate_row_t *m)
{
	memset(m, 0, sizeof *m);
	ab_team_name(p, m->name, sizeof m->name);
	if (p->role >= 0 && p->role < AB_ROLES)
		snprintf(m->role, sizeof m->role, "%s", ab_roles[p->role].tag);
	uint8_t n = 0;
	if (p->cards & AB_TEAM_CARD_A)
		m->cards[n++] = 'A';
	if (p->cards & AB_TEAM_CARD_B)
		m->cards[n++] = 'B';
	m->has_pos = p->has_pos;
	m->old = p->old;
	if (p->has_pos) {
		ab_team_dist(p, m->dist, sizeof m->dist);
		snprintf(m->dir, sizeof m->dir, "%s", ab_team_dir(p));
		ab_team_age(p->pos_ms, ui_st.now_ms, m->age, sizeof m->age);
	}
}

static uint16_t count(void)
{
	return ab_team_count();
}

static void to_target(const ab_team_mate_t *p, ui_target_t *t)
{
	memset(t, 0, sizeof *t);
	t->id = p->id;
	t->group = false;
	ab_team_name(p, t->name, sizeof t->name);
}

// PTT on the list talks to the player focused, privately (ui_app.c's focus target)
static bool target(uint16_t i, ui_target_t *t)
{
	ab_team_mate_t p;
	if (i > 0xFF || !ab_team_get((uint8_t)i, &p))
		return false;
	to_target(&p, t);
	return true;
}

static void draw_equipe(void)
{
	static ab_equipe_t e;
	memset(&e, 0, sizeof e);
	uint8_t n = ab_team_count();
	if (sel >= n)
		sel = n > 0 ? (uint8_t)(n - 1u) : 0;
	// the rows that fit, the selected one among them
	uint8_t first = sel >= AB_EQUIPE_MAX ? (uint8_t)(sel - AB_EQUIPE_MAX + 1u) : 0;
	ab_team_mate_t p;
	for (uint8_t i = first; e.n < AB_EQUIPE_MAX && ab_team_get(i, &p); i++)
		row(&p, &e.m[e.n++]);
	e.sel = (uint8_t)(sel - first);
	snprintf(e.sub, sizeof e.sub, "%u membre%s, par distance", (unsigned)n, n > 1 ? "s" : "");
	ab_equipe_draw(&e);
}

bool ab_equipe_nopos(void)
{
	ab_team_mate_t p;
	uint8_t scr = ui_frame()->scr;
	if (scr == SCR_AB_EQUIPE)
		return ab_team_get(sel, &p) && !p.has_pos;
	return scr == SCR_AB_FICHE && ab_team_find(fiche_id, &p) && !p.has_pos;
}

// PTT the screen kept from the radio: the simulator's pttDown on a player without a position
static bool ptt_key(const input_event_t *ev)
{
	if (ev->gesture == GESTURE_DOWN)
		ui_toast("Sans position");
	return true;
}

static void enter_equipe(void)
{
	sel = 0;
	ab_ptt_sync();
}

static bool key_equipe(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	uint16_t n = count();
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press && n > 0) {
			sel = (uint8_t)((sel + (ev->action == ACT_NAV_DOWN ? 1u : n - 1u)) % n);
			ui_frame()->focus = sel;
			ui_focus_changed();
			ab_ptt_sync();
		}
		return true;
	case ACT_PTT:
		return ptt_key(ev);
	case ACT_ENC_STEP:
		return true;
	case ACT_SELECT: {
		ab_team_mate_t p;
		if (ev->gesture == GESTURE_PRESS && ab_team_get(sel, &p)) {
			fiche_id = p.id;
			ui_push(SCR_AB_FICHE, sel);
		}
		return true;
	}
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(1);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_equipe_screen = {
	.name = "ab-equipe", .flags = SF_FIELD, .key = key_equipe, .draw = draw_equipe, .enter = enter_equipe,
	.count = count, .target = target,
};

static uint16_t count_fiche(void)
{
	ab_team_mate_t p;
	return ab_team_find(fiche_id, &p) ? 1 : 0;
}

static bool target_fiche(uint16_t i, ui_target_t *t)
{
	ab_team_mate_t p;
	if (i != 0 || !ab_team_find(fiche_id, &p))
		return false;
	to_target(&p, t);
	return true;
}

// The newest message received from id into out ("" none)
static void last_msg(uint32_t id, char *out, size_t n)
{
	static ui_msg_t msg;
	uint32_t best = 0xFFFFFFFFu;
	out[0] = '\0';
	for (uint16_t i = 0, c = ui_svc_msg_count(); i < c; i++)
		if (ui_svc_msg_get(i, &msg) && !msg.sent && msg.src == id && msg.age_ms < best) {
			best = msg.age_ms;
			size_t l = strlen(msg.text);
			if (l >= n)
				l = n - 1;
			memcpy(out, msg.text, l);
			out[l] = '\0';
		}
}

static void draw_fiche(void)
{
	static ab_mate_row_t m;
	ab_team_mate_t p;
	if (ab_team_find(fiche_id, &p)) {
		row(&p, &m);
		last_msg(p.id, m.msg, sizeof m.msg);
	} else {
		// gone from the table (a dozen newer players heard since): the ID alone
		memset(&m, 0, sizeof m);
		snprintf(m.name, sizeof m.name, "ID %lu", (unsigned long)fiche_id);
	}
	ab_fiche_draw(&m);
}

static bool key_fiche(const input_event_t *ev)
{
	switch (ev->action) {
	case ACT_PTT:
		return ptt_key(ev);
	case ACT_NAV_LEFT:	// P1: write to the player
	case ACT_CONTEXT: {	// #
		ab_team_mate_t p;
		if (ev->gesture == GESTURE_PRESS && ab_team_find(fiche_id, &p)) {
			char name[AB_TEXT_MAX];
			ab_team_name(&p, name, sizeof name);
			ab_msg_dest_preset(p.id, false, name);
			ui_push(SCR_AB_TEXTE, 0);
		}
		return true;
	}
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(1);
		return true;
	case ACT_NAV_UP:
	case ACT_NAV_DOWN:
	case ACT_ENC_STEP:
	case ACT_SELECT:
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_fiche_screen = {
	.name = "ab-fiche", .flags = SF_FIELD, .key = key_fiche, .draw = draw_fiche,
	.count = count_fiche, .target = target_fiche,
};
