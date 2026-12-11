// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// The team heard on the air (ab_team.h), and ab_view_tick, which feeds it with every view
#include <stdio.h>
#include <string.h>
#include "ab_team.h"
#include "ab_aqui.h"
#include "ab_cot.h"
#include "ab_hooks.h"
#include "ab_ident.h"
#include "ab_msg.h"
#include "ab_pos.h"
#include "ui_nav.h"
#include "ui_screens.h"
#if CONFIG_AB_POSITION
#include "dmr/dmrDataService.h"
_Static_assert(DMR_UDP_PORT_COT == AB_COT_PORT, "the data service hands over the events sent to the command post");
#endif

static ab_team_mate_t team[AB_TEAM_HEARD];
static uint32_t team_now;	// the time the table is at

// The roles heard, by ID (a radio may send its position before it is heard on voice); the oldest goes when full
static struct {
	uint32_t id;
	uint8_t role;
} roles[AB_TEAM_ROLES];
static uint8_t roles_next;

// The events the radio task hands over (ab_team_role_rx): one writer, one reader, each moving its own index
#define RX_RING	4
static struct {
	uint32_t id;
	uint8_t role;
} rx_ring[RX_RING];
static volatile uint8_t rx_head, rx_tail;

void ab_team_clear(void)
{
	memset(team, 0, sizeof team);
	memset(roles, 0, sizeof roles);
	roles_next = 0;
	rx_tail = rx_head;
	team_now = 0;
}

void ab_team_now(uint32_t now_ms)
{
	team_now = now_ms;
}

void ab_team_role_heard(uint32_t id, uint8_t role)
{
	if (id == 0 || role >= AB_ROLES)
		return;
	for (uint8_t i = 0; i < AB_TEAM_ROLES; i++)
		if (roles[i].id == id) {
			roles[i].role = role;
			return;
		}
	roles[roles_next].id = id;
	roles[roles_next].role = role;
	roles_next = (uint8_t)((roles_next + 1u) % AB_TEAM_ROLES);
}

int ab_team_role(uint32_t id)
{
	for (uint8_t i = 0; id != 0 && i < AB_TEAM_ROLES; i++)
		if (roles[i].id == id)
			return roles[i].role;
	return -1;
}

void ab_team_role_rx(uint32_t src, const uint8_t *ev, int length)
{
	char atak[24];
	int r;
	if (src == 0 || length <= 0 || !ab_cot_role(ev, (size_t)length, atak, sizeof atak) || (r = ab_role_atak(atak)) < 0)
		return;
	uint8_t next = (uint8_t)((rx_head + 1u) % RX_RING);
	if (next == rx_tail)
		return;		// the UI hasn't taken the others yet: this one is lost, the next position brings it again
	rx_ring[rx_head].id = src;
	rx_ring[rx_head].role = (uint8_t)r;
	rx_head = next;
}

// The roles the radio task handed over, into the table
static void roles_take(void)
{
	while (rx_tail != rx_head) {
		ab_team_role_heard(rx_ring[rx_tail].id, rx_ring[rx_tail].role);
		rx_tail = (uint8_t)((rx_tail + 1u) % RX_RING);
	}
}

#if CONFIG_AB_POSITION
// The DMR data service: a UDP datagram to us on the command post's port (dmrDataService.h), from the radio task
void dmrDataServiceCotRx(uint32_t src, const uint8_t *payload, int length)
{
	ab_team_role_rx(src, payload, length);
}
#endif

// A copy as the lists show it: an old position said so, the role heard
static void out_copy(const ab_team_mate_t *e, ab_team_mate_t *out)
{
	*out = *e;
	uint32_t age = team_now - e->pos_ms;
	out->old = e->has_pos && (int32_t)age >= 0 && age >= AB_TEAM_POS_OLD_MS;
	out->role = (int8_t)ab_team_role(out->id);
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
	if ((int32_t)(when_ms - team_now) > 0)
		team_now = when_ms;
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
	team_now = now_ms;
	roles_take();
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
	team_now = now_ms;
	roles_take();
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
			out_copy(&team[k], out);
			return true;
		}
	}
	return false;
}

bool ab_team_find(uint32_t id, ab_team_mate_t *out)
{
	for (uint8_t k = 0; id != 0 && k < AB_TEAM_HEARD; k++)
		if (team[k].id == id) {
			out_copy(&team[k], out);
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
		snprintf(out, len, "%lu min", (unsigned long)((s + 30u) / 60u));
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
	ab_msg_tick(now_ms);
	// PTT on A qui talked to its row and keeps it: Home follows when the transmission ends, as in the simulator
	static bool aqui_tx;
	uint8_t top = ui_frame()->scr;
	bool tx = v->state == RS_TX && !v->tx_auto;
	if (top == SCR_AB_AQUI && tx) {
		if (!aqui_tx)
			ab_aqui_keep();
		aqui_tx = true;
	}
	else if (!tx && aqui_tx) {
		aqui_tx = false;
		if (top == SCR_AB_AQUI)
			ui_go_home();
	} else if (top != SCR_AB_AQUI)
		aqui_tx = false;
	// Equipe and Fiche show the age of the positions: drawn again once a second
	static uint32_t aged;
	uint8_t scr = ui_frame()->scr;
	if ((scr == SCR_AB_EQUIPE || scr == SCR_AB_FICHE) && now_ms - aged >= 1000u) {
		aged = now_ms;
		ui_dirty();
	}
}
