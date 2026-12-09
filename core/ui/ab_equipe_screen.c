// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Equipe and Fiche on the radio. The radio keeps no table of the team's positions: what it knows is the position the
// current or last DMR caller sent in its call (radio_dmr_view_t), with its distance and bearing from us once our own
// position is known. So the list holds that caller when it has one, else nothing. Up / Down move, OK opens the
// Fiche, PTT talks to the player focused (once), P2 opens the apps, Back returns
#include <stdio.h>
#include <string.h>
#include "ab_equipe.h"
#include "ui_nav.h"
#include "ui_screens.h"

static uint8_t sel;

#if CONFIG_DMR
// The caller with a position: the call going on, else the last one heard
static const radio_dmr_call_t *caller(const radio_view_t *v, uint32_t *ms)
{
	const radio_dmr_call_t *c = &v->dmr.call;
	if (v->dmr.state != RDMR_IDLE && c->gps_valid && c->gps_range && c->src != v->dmr.own_id) {
		*ms = ui_st.now_ms;
		return c;
	}
	if (v->dmr.last_ms != 0 && v->dmr.last.gps_valid && v->dmr.last.gps_range) {
		*ms = v->dmr.last_ms;
		return &v->dmr.last;
	}
	return NULL;
}
#endif

// The team as the radio knows it: 0 or 1 row
static uint8_t mates(ab_mate_row_t *m, uint32_t *id)
{
	memset(m, 0, sizeof *m);
#if CONFIG_DMR
	uint32_t ms = 0;
	const radio_dmr_call_t *c = caller(ui_view(), &ms);
	if (c == NULL)
		return 0;
	static const char *const dir[8] = { "N", "NE", "E", "SE", "S", "SO", "O", "NO" };
	snprintf(m->role, sizeof m->role, "DMR");	// no roles on the radio: how it was heard
	if (c->src_name[0])
		snprintf(m->name, sizeof m->name, "%s", c->src_name);
	else
		snprintf(m->name, sizeof m->name, "%lu", (unsigned long)c->src);
	m->has_pos = true;
	if (c->gps_dist_m >= 10000u)
		snprintf(m->dist, sizeof m->dist, "%lu km", (unsigned long)(c->gps_dist_m / 1000u));
	else
		snprintf(m->dist, sizeof m->dist, "%lu m", (unsigned long)c->gps_dist_m);
	snprintf(m->dir, sizeof m->dir, "%s", dir[((c->gps_bearing % 360u) * 2u + 45u) / 90u % 8u]);
	snprintf(m->cards, sizeof m->cards, "A");
	uint32_t age = (ui_st.now_ms - ms) / 1000u;
	if (age < 60u)
		snprintf(m->age, sizeof m->age, "%lu s", (unsigned long)age);
	else
		snprintf(m->age, sizeof m->age, "%lu min", (unsigned long)(age / 60u));
	if (id != NULL)
		*id = c->src;
	return 1;
#else
	(void)id;
	return 0;
#endif
}

static uint16_t count(void)
{
	ab_mate_row_t m;
	return mates(&m, NULL);
}

// PTT on the list or the Fiche talks to the player focused, privately (ui_app.c's focus target)
static bool target(uint16_t i, ui_target_t *t)
{
	ab_mate_row_t m;
	uint32_t id = 0;
	if (i != 0 || mates(&m, &id) == 0)
		return false;
	memset(t, 0, sizeof *t);
	t->id = id;
	t->group = false;
	snprintf(t->name, sizeof t->name, "%.*s", (int)(sizeof t->name - 1), m.name);
	return true;
}

static void draw_equipe(void)
{
	static ab_equipe_t e;
	memset(&e, 0, sizeof e);
	e.n = mates(&e.m[0], NULL);
	if (sel >= e.n)
		sel = 0;
	e.sel = sel;
	snprintf(e.sub, sizeof e.sub, "%u membre%s, par distance", (unsigned)e.n, e.n > 1 ? "s" : "");
	ab_equipe_draw(&e);
}

static void enter_equipe(void)
{
	sel = 0;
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
		}
		return true;
	case ACT_ENC_STEP:
		return true;
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS && n > 0)
			ui_push(SCR_AB_FICHE, sel);
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_APPS, 0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_equipe_screen = {
	.name = "ab-equipe", .flags = SF_FIELD, .key = key_equipe, .draw = draw_equipe, .enter = enter_equipe,
	.count = count, .target = target,
};

static void draw_fiche(void)
{
	ab_mate_row_t m;
	if (mates(&m, NULL) == 0) {
		// the position is gone (a reset): the row as Equipe shows a player without one
		snprintf(m.role, sizeof m.role, "DMR");
		snprintf(m.name, sizeof m.name, "?");
	}
	ab_fiche_draw(&m);
}

static bool key_fiche(const input_event_t *ev)
{
	switch (ev->action) {
	case ACT_NAV_LEFT:	// P1: write to the player
	case ACT_CONTEXT:	// #
		if (ev->gesture == GESTURE_PRESS)
			ui_toast("Pas encore sur la radio");
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_APPS, 0);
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
	.count = count, .target = target,
};
