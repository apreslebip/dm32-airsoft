// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The Texte app on the radio (apps menu item 1): the four quick messages and "Ecrire un message", sent as DMR text
// to the talk target, or with the knob to a talkgroup of the channel's RX group list or a player heard (ab_team.h).
// The quick messages are the store's (ab_store.h). Up / Down move, OK opens the
// review (relire) or the typing screen (ecrire), OK held edits a quick message, # opens the history (msgs), P2 the
// apps, Back returns. Also what the other Texte screens share: the destination, the text, the messages sent from here
#include <stdio.h>
#include <string.h>
#include "ab_msg.h"
#include "ab_team.h"
#include "codeplug/codeplug.h"
#include "hal_time.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define DEST_MAX	16	// the talk target, the RX group list's talkgroups, then the players heard that fit

ab_msg_dest_t ab_msg_to;
char ab_msg_text[AB_MSG_LEN * 2 + 1];
int8_t ab_msg_quick_edit = -1;
static ab_msg_dest_t preset;	// id 0: none

static ab_msg_dest_t dests[DEST_MAX];
static uint8_t dest_n, dest_i, sel;
static ab_sent_t sent[AB_SENT_MAX];
static uint8_t sent_n;

static char card(void)
{
#if CONFIG_DUAL_WATCH
	return ui_st.dual.on && ui_st.dual.sel ? 'B' : 'A';
#else
	return 'A';
#endif
}

void ab_msg_dest_line(ab_dest_t *d, bool count, const char *text)
{
	d->card = card();
	snprintf(d->name, sizeof d->name, "%s", ab_msg_to.name);
	d->count[0] = '\0';
	if (count) {
		unsigned n = 0;
		for (const char *s = text; *s; s++)
			n += ((unsigned char)*s & 0xC0u) != 0x80u;
		snprintf(d->count, sizeof d->count, "%u / %u", n, (unsigned)AB_MSG_LEN);
	}
}

void ab_msg_dest_preset(uint32_t id, bool group, const char *name)
{
	preset.id = id;
	preset.group = group;
	snprintf(preset.name, sizeof preset.name, "%s", name);
}

#if CONFIG_DMR
static bool dest_has(uint32_t id, bool group)
{
	for (uint8_t k = 0; k < dest_n; k++)
		if (dests[k].id == id && dests[k].group == group)
			return true;
	return false;
}
#endif

// Where a message can go from this channel: the talk target first, then the talkgroups of its RX group list, then the
// players heard, nearest first (privately). On FM, the channel's name and no ID (a send says why it can't)
static void dests_build(void)
{
	const radio_view_t *v = ui_view();
	dest_n = 0;
	dest_i = 0;
	memset(dests, 0, sizeof dests);
#if CONFIG_DMR
	if (v->ch.mode == RADIO_MODE_DMR) {
		ab_msg_dest_t *d = &dests[dest_n++];
		d->id = v->dmr.target_id;
		d->group = !v->dmr.target_private;
		if (v->dmr.target_name[0])
			snprintf(d->name, sizeof d->name, "%s", v->dmr.target_name);
		else
			snprintf(d->name, sizeof d->name, "%s %lu", d->group ? "TG" : "ID", (unsigned long)d->id);
		static listen_list_t l;
		if (v->ch.listen_list != 0 && codeplug_listen_list(v->ch.listen_list, &l)) {
			for (uint8_t i = 0; i < l.count && i < CODEPLUG_LIST_LEN && dest_n < DEST_MAX; i++) {
				contact_t c;
				if (!codeplug_contact(l.contacts[i], &c) || c.type != CONTACT_GROUP)
					continue;
				if (dest_has(c.id, true))
					continue;
				d = &dests[dest_n++];
				d->id = c.id;
				d->group = true;
				snprintf(d->name, sizeof d->name, "%s", c.name);
			}
		}
		ab_team_mate_t p;
		for (uint8_t i = 0; dest_n < DEST_MAX && ab_team_get(i, &p); i++) {
			if (dest_has(p.id, false))
				continue;
			d = &dests[dest_n++];
			d->id = p.id;
			d->group = false;
			ab_team_name(&p, d->name, sizeof d->name);
		}
	}
#endif
	if (dest_n == 0) {
		dest_n = 1;
		snprintf(dests[0].name, sizeof dests[0].name, "%s", v->ch.name);
	}
	// a destination asked for (Fiche: Message): selected, first if the channel's list doesn't have it
	if (preset.id != 0) {
		uint8_t k = 0;
		while (k < dest_n && !(dests[k].id == preset.id && dests[k].group == preset.group))
			k++;
		if (k == dest_n) {
			k = 0;
			memmove(&dests[1], &dests[0], (size_t)(DEST_MAX - 1) * sizeof dests[0]);
			dests[0] = preset;
			if (dest_n < DEST_MAX)
				dest_n++;
		}
		dest_i = k;
		preset.id = 0;
	}
	ab_msg_to = dests[dest_i];
}

uint8_t ab_msg_sent_count(void) { return sent_n; }

const ab_sent_t *ab_msg_sent(uint8_t i) { return i < sent_n ? &sent[i] : NULL; }

void ab_msg_sent_delete(uint8_t i)
{
	if (i >= sent_n)
		return;
	memmove(&sent[i], &sent[i + 1], (size_t)(sent_n - i - 1u) * sizeof sent[0]);
	sent_n--;
}

void ab_msg_sent_clear(void) { sent_n = 0; }

bool ab_msg_send(void)
{
	static char msg[64];
	if (ab_msg_to.id == 0) {
		ui_toast("Pas de texte en FM");
		return false;
	}
	const radio_view_t *v = ui_view();
	if (v->packet_deny != TXDENY_NONE) {
		ui_toast(ui_deny_text(v, v->packet_deny, msg, sizeof msg));
		return false;
	}
	if (!(ui_svc_features() & UI_FEAT_SMS) || !ui_svc_msg_send(ab_msg_to.id, ab_msg_to.group, ab_msg_text)) {
		ui_toast("Pas envoyé : réessayer");
		return false;
	}
	if (sent_n == AB_SENT_MAX)
		sent_n--;
	memmove(&sent[1], &sent[0], (size_t)sent_n * sizeof sent[0]);
	sent_n++;
	sent[0].ms = hal_millis();
	sent[0].card = card();
	snprintf(sent[0].name, sizeof sent[0].name, "%s", ab_msg_to.name);
	snprintf(sent[0].text, sizeof sent[0].text, "%s", ab_msg_text);
	snprintf(msg, sizeof msg, "Message envoyé : %s", ab_msg_to.name);
	ui_go_home();
	ui_toast(msg);
	return true;
}

static void draw(void)
{
	static ab_texte_t m;
	memset(&m, 0, sizeof m);
	ab_msg_dest_line(&m.d, false, "");
	m.sel = sel;
	for (uint8_t i = 0; i < AB_QUICK_N; i++)
		snprintf(m.quick[i], sizeof m.quick[i], "%s", ab_quick_get(i));
	ab_texte_draw(&m);
}

static void enter(void)
{
	sel = 0;
	dests_build();
}

static bool key(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	switch (ev->action) {
	case ACT_NAV_DOWN:
	case ACT_NAV_UP:
		if (press)
			sel = (uint8_t)((sel + (ev->action == ACT_NAV_DOWN ? 1u : 4u)) % 5u);
		return true;
	case ACT_ENC_STEP:
		if (dest_n > 0) {
			dest_i = (uint8_t)((dest_i + (ev->value > 0 ? 1u : dest_n - 1u)) % dest_n);
			ab_msg_to = dests[dest_i];
		}
		return true;
	case ACT_SELECT:
		if (ev->gesture == GESTURE_PRESS) {
			ab_msg_quick_edit = -1;
			if (sel == AB_QUICK_N) {
				ab_msg_text[0] = '\0';
				ui_push(SCR_AB_ECRIRE, 0);
			} else if (ab_quick_get(sel)[0] == '\0') {
				ui_toast("Message vide");
			} else {
				snprintf(ab_msg_text, sizeof ab_msg_text, "%s", ab_quick_get(sel));
				ui_push(SCR_AB_RELIRE, 0);
			}
		} else if (ev->gesture == GESTURE_LONG && sel < AB_QUICK_N) {
			ab_msg_quick_edit = (int8_t)sel;
			snprintf(ab_msg_text, sizeof ab_msg_text, "%s", ab_quick_get(sel));
			ui_push(SCR_AB_ECRIRE, 0);
		}
		return true;
	case ACT_CONTEXT:
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_MSGS, 0);
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_push(SCR_AB_APPS, 0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_texte_screen = {
	.name = "ab-texte", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
