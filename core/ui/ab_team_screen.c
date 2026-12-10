// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// The team heard on the air (ab_team.h), and ab_view_tick, which feeds it with every view
#include <stdio.h>
#include <string.h>
#include "ab_team.h"
#include "ab_hooks.h"
#include "ab_msg.h"
#include "ab_pos.h"
#include "ui_nav.h"
#include "ui_screens.h"

static ab_team_mate_t team[AB_TEAM_HEARD];

void ab_team_clear(void)
{
	memset(team, 0, sizeof team);
}

#if CONFIG_DMR
void ab_team_heard(const radio_dmr_call_t *c, uint8_t card, uint32_t when_ms)
{
	if (c->src == 0)
		return;
	ab_team_mate_t *e = NULL, *old = &team[0];
	for (uint8_t i = 0; i < AB_TEAM_HEARD && e == NULL; i++) {
		if (team[i].id == c->src)
			e = &team[i];
		else if (old->id != 0 && (team[i].id == 0 || team[i].heard_ms < old->heard_ms))
			old = &team[i];	// an empty slot, else the one heard longest ago
	}
	if (e == NULL) {
		e = old;
		memset(e, 0, sizeof *e);
		e->id = c->src;
	}
	e->heard_ms = when_ms;
	e->cards |= card;
	if (c->src_name[0])
		snprintf(e->name, sizeof e->name, "%s", c->src_name);
	// A call without a position leaves the last one (its age grows); one whose distance the radio couldn't work
	// out (our own position unknown) can't be shown by distance, so it is not taken
	if (c->gps_valid && c->gps_range) {
		e->has_pos = true;
		e->dist_m = c->gps_dist_m;
		e->bearing = c->gps_bearing;
		e->pos_ms = when_ms;
	}
}
#endif

void ab_team_from_view(const radio_view_t *v, uint8_t card, uint32_t now_ms)
{
#if CONFIG_DMR
	static uint32_t last_seen;	// the last call's time already taken
	const radio_dmr_view_t *d = &v->dmr;
	// a call that plays (not one on another talkgroup we don't play, not ours)
	if (d->state == RDMR_RX && d->call.src != d->own_id)
		ab_team_heard(&d->call, card, now_ms);
	if (d->last_ms != 0 && d->last_ms != last_seen) {
		last_seen = d->last_ms;
		if (d->last.src != d->own_id)
			ab_team_heard(&d->last, card, d->last_ms - now_ms < 0x80000000u ? now_ms : d->last_ms);
	}
#else
	(void)v;
	(void)card;
	(void)now_ms;
#endif
}

uint8_t ab_team_count(void)
{
	uint8_t n = 0;
	for (uint8_t i = 0; i < AB_TEAM_HEARD; i++)
		n += team[i].id != 0;
	return n;
}

// a goes before b: a position before none, then the nearest, then the last heard
static bool before(const ab_team_mate_t *a, const ab_team_mate_t *b)
{
	if (a->has_pos != b->has_pos)
		return a->has_pos;
	if (a->has_pos && a->dist_m != b->dist_m)
		return a->dist_m < b->dist_m;
	return (int32_t)(a->heard_ms - b->heard_ms) > 0;
}

bool ab_team_get(uint8_t i, ab_team_mate_t *out)
{
	// the i-th: the one with exactly i others before it (a dozen rows, no sorted copy kept)
	for (uint8_t k = 0; k < AB_TEAM_HEARD; k++) {
		if (team[k].id == 0)
			continue;
		uint8_t rank = 0;
		for (uint8_t j = 0; j < AB_TEAM_HEARD; j++)
			if (j != k && team[j].id != 0 && (before(&team[j], &team[k]) || (!before(&team[k], &team[j]) && j < k)))
				rank++;
		if (rank == i) {
			*out = team[k];
			return true;
		}
	}
	return false;
}

bool ab_team_find(uint32_t id, ab_team_mate_t *out)
{
	for (uint8_t k = 0; id != 0 && k < AB_TEAM_HEARD; k++)
		if (team[k].id == id) {
			*out = team[k];
			return true;
		}
	return false;
}

void ab_team_name(const ab_team_mate_t *m, char *out, uint8_t len)
{
	if (m->name[0])
		snprintf(out, len, "%s", m->name);
	else
		snprintf(out, len, "ID %lu", (unsigned long)m->id);
}

void ab_team_dist(const ab_team_mate_t *m, char *out, uint8_t len)
{
	if (m->dist_m >= 10000u)
		snprintf(out, len, "%lu km", (unsigned long)(m->dist_m / 1000u));
	else
		snprintf(out, len, "%lu m", (unsigned long)m->dist_m);
}

const char *ab_team_dir(const ab_team_mate_t *m)
{
	static const char *const d[8] = { "N", "NE", "E", "SE", "S", "SO", "O", "NO" };
	return d[((m->bearing % 360u) + 22u) / 45u % 8u];
}

void ab_team_age(uint32_t since_ms, uint32_t now_ms, char *out, uint8_t len)
{
	uint32_t s = (now_ms - since_ms) / 1000u;
	if (s < 60u)
		snprintf(out, len, "%lu s", (unsigned long)s);
	else
		snprintf(out, len, "%lu min", (unsigned long)(s / 60u));
}

void ab_view_tick(const radio_view_t *v, uint32_t now_ms)
{
	uint8_t card = AB_TEAM_CARD_A;
#if CONFIG_DUAL_WATCH
	if (ui_st.dual.on && ui_st.dual.sel)
		card = AB_TEAM_CARD_B;
#endif
	ab_team_from_view(v, card, now_ms);
	ab_pos_tick(v, now_ms);
	ab_ptt_sync();
	ab_msg_cards_tick();
	ab_discret_tick(now_ms);
	// Equipe and Fiche show the age of the positions: drawn again once a second
	static uint32_t aged;
	uint8_t scr = ui_frame()->scr;
	if ((scr == SCR_AB_EQUIPE || scr == SCR_AB_FICHE) && now_ms - aged >= 1000u) {
		aged = now_ms;
		ui_dirty();
	}
}
