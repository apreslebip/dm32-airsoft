// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The Texte app on the radio (apps menu item 1): the four quick messages and "Ecrire un message", sent as DMR text.
// The knob goes through the cards first (A, then with B under A: B and "A et B"), then A's other destinations (the
// talkgroups of its RX group list, the players with a position, nearest first), as the simulator's texte. A card's
// destination is its talk target (B's: its channel, as the simulator names it); "A et B" sends to both, one after the
// other: PTT is taken to the other card for its send and given back (ab_msg_tick). A message takes 140 characters in
// DMR; FM text needs a modem the radio doesn't have yet, so OK on a card on FM is refused, as the simulator does.
// The quick messages are the store's (ab_store.h). Up / Down move, OK opens the review (relire) or the typing screen
// (ecrire), OK held edits a quick message, # opens the history (msgs), P2 the apps, Back returns. Also what the other
// Texte screens share: the destination, the text, the messages sent from here and their delivery
#include <stdio.h>
#include <string.h>
#include "ab_msg.h"
#include "ab_pos.h"
#include "ab_team.h"
#include "codeplug/codeplug.h"
#include "hal_time.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

#define DEST_MAX	20	// A, B, A et B, A's RX group list's talkgroups, then the players that fit
#define TUNE_MS		3000	// the other card's channel on the radio after PTT went there, at most
#define DONE_MS		130000	// a send's end, at most (the data service gives up after UDP_WAIT_MS)

ab_msg_dest_t ab_msg_to;
bool ab_msgs_from_texte;
char ab_msg_text[AB_MSG_LEN * 2 + 1];
int8_t ab_msg_quick_edit = -1;
static ab_msg_dest_t preset;	// id 0: none

static ab_msg_dest_t dests[DEST_MAX];
static uint8_t dest_n, dest_i, sel;
static ab_sent_t sent[AB_SENT_MAX];
static uint8_t sent_n;

// A card as Texte sees it: its channel's mode, talk target and name
typedef struct {
	bool ok;		// the card is there (B: under A)
	bool dmr;
	uint32_t id;		// its talk target, 0 none
	bool group;
	char target[AB_TEXT_MAX];	// the target's name ("TG 9" without one)
	char chan[AB_TEXT_MAX];		// the channel's name
	uint16_t listen_list;
} card_t;

// The card PTT is on: 'A', or 'B' when dual watch's B is selected
static char ptt_card(void)
{
#if CONFIG_DUAL_WATCH
	return ui_st.dual.on && ui_st.dual.sel ? 'B' : 'A';
#else
	return 'A';
#endif
}

// s into d (n bytes), cut to fit
static void cut(char *d, size_t n, const char *s)
{
	size_t l = strlen(s);
	if (l >= n)
		l = n - 1;
	memcpy(d, s, l);
	d[l] = '\0';
}

static void target_name(char *d, size_t n, const char *name, uint32_t id, bool group)
{
	if (name[0])
		snprintf(d, n, "%s", name);
	else
		snprintf(d, n, "%s %lu", group ? "TG" : "ID", (unsigned long)id);
}

// Card l: the radio's view for the one PTT is on, the codeplug's channel for the other (its own contact)
static void card_get(char l, card_t *k)
{
	memset(k, 0, sizeof *k);
	if (l == ptt_card()) {
		const radio_view_t *v = ui_view();
		k->ok = true;
		snprintf(k->chan, sizeof k->chan, "%s", v->ch.name);
#if CONFIG_DMR
		k->dmr = v->ch.mode == RADIO_MODE_DMR;
		if (k->dmr) {
			k->id = v->dmr.target_id;
			k->group = !v->dmr.target_private;
			target_name(k->target, sizeof k->target, v->dmr.target_name, k->id, k->group);
			k->listen_list = v->ch.listen_list;
		}
#endif
		return;
	}
#if CONFIG_DUAL_WATCH && CONFIG_DMR
	if (!ui_st.dual.on)
		return;
	const ui_dual_pane_t *p = &ui_st.dual.pane[l == 'B'];
	k->ok = true;
	snprintf(k->chan, sizeof k->chan, "%s", p->name);
	static channel_t ch;
	contact_t c;
	k->dmr = p->mode == RADIO_MODE_DMR;
	if (k->dmr && !p->vfo && codeplug_channel(p->number, &ch)) {
		uint16_t def = codeplug_channel_talk_contact(&ch);
		if (def && codeplug_contact(def, &c)) {
			k->id = c.id;
			k->group = c.type != CONTACT_PRIVATE;
			target_name(k->target, sizeof k->target, c.name, c.id, k->group);
		}
		k->listen_list = ch.listen_list;
	}
#endif
}

void ab_msg_dest_line(ab_dest_t *d, bool count, const char *text)
{
	d->card = ab_msg_to.card ? ab_msg_to.card : 'A';
	snprintf(d->name, sizeof d->name, "%s", ab_msg_to.name);
	d->count[0] = '\0';
	if (count) {
		unsigned n = 0;
		for (const char *s = text; *s; s++)
			n += ((unsigned char)*s & 0xC0u) != 0x80u;
		unsigned max = ab_msg_quick_edit >= 0 ? (unsigned)AB_QUICK_LEN : ab_msg_max();
		snprintf(d->count, sizeof d->count, "%u / %u", n, max);
	}
}

unsigned ab_msg_max(void)
{
	card_t a, b;
	card_get('A', &a);
	card_get('B', &b);
	bool fm = (ab_msg_to.card != 'B' && !a.dmr) || (ab_msg_to.card != 'A' && !b.dmr);
	return fm ? AB_MSG_FM_LEN : AB_MSG_LEN;
}

void ab_msg_dest_preset(uint32_t id, bool group, const char *name)
{
	preset.card = 'A';
	preset.id = id;
	preset.group = group;
	snprintf(preset.name, sizeof preset.name, "%s", name);
}

#if CONFIG_DMR
static bool dest_has(uint32_t id, bool group)
{
	for (uint8_t k = 0; k < dest_n; k++)
		if (dests[k].card == 'A' && dests[k].id == id && dests[k].group == group)
			return true;
	return false;
}
#endif

static ab_msg_dest_t *dest_add(char card)
{
	ab_msg_dest_t *d = &dests[dest_n++];
	memset(d, 0, sizeof *d);
	d->card = card;
	return d;
}

// Where a message can go, in the knob's order: A's target, B's and both (B under A), then A's RX group list's
// talkgroups and the players with a position, nearest first (privately). On FM the channel's name and no ID: a send
// says why it can't
static void dests_build(void)
{
	card_t a, b;
	card_get('A', &a);
	card_get('B', &b);
	dest_n = 0;
	dest_i = 0;
	ab_msg_dest_t *d = dest_add('A');
	d->id = a.id;
	d->group = a.group;
	snprintf(d->name, sizeof d->name, "%s", a.dmr ? a.target : a.chan);
	if (b.ok) {
		d = dest_add('B');
		d->id = b.id;
		d->group = b.group;
		snprintf(d->name, sizeof d->name, "%s", b.chan);
		d = dest_add('X');
		d->id = a.id;
		d->group = a.group;
		d->id_b = b.id;
		d->group_b = b.group;
		char both[2 * AB_TEXT_MAX + 4];
		snprintf(both, sizeof both, "%s + %s", a.dmr ? a.target : a.chan, b.chan);
		cut(d->name, sizeof d->name, both);
	}
#if CONFIG_DMR
	if (a.dmr) {
		static listen_list_t l;
		if (a.listen_list != 0 && codeplug_listen_list(a.listen_list, &l)) {
			for (uint8_t i = 0; i < l.count && i < CODEPLUG_LIST_LEN && dest_n < DEST_MAX; i++) {
				contact_t c;
				if (!codeplug_contact(l.contacts[i], &c) || c.type != CONTACT_GROUP || dest_has(c.id, true))
					continue;
				d = dest_add('A');
				d->id = c.id;
				d->group = true;
				snprintf(d->name, sizeof d->name, "%s", c.name);
			}
		}
		ab_team_mate_t p;
		for (uint8_t i = 0; dest_n < DEST_MAX && ab_team_get(i, &p) && p.has_pos; i++) {
			if (dest_has(p.id, false))
				continue;
			d = dest_add('A');
			d->id = p.id;
			ab_team_name(&p, d->name, sizeof d->name);
		}
	}
#endif
	// a destination asked for (Fiche: Message): selected, after the cards if A's list doesn't have it
	if (preset.id != 0) {
		uint8_t k = 0;
		while (k < dest_n && !(dests[k].card == 'A' && dests[k].id == preset.id && dests[k].group == preset.group))
			k++;
		if (k == dest_n) {
			k = b.ok ? 3 : 1;
			if (dest_n == DEST_MAX)
				dest_n--;
			memmove(&dests[k + 1], &dests[k], (size_t)(dest_n - k) * sizeof dests[0]);
			dests[k] = preset;
			dest_n++;
		}
		dest_i = k;
		preset.id = 0;
	}
	ab_msg_to = dests[dest_i];
}

void ab_texte_select(uint8_t row)
{
	sel = row < 5u ? row : 0;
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

// The data service's last text message result: ui_svc_data.c's, none without the data service
__attribute__((weak)) uint8_t ab_sms_result(uint32_t *serial)
{
	*serial = 0;
	return AB_SMS_NONE;
}

// The send going on: one leg a card, the one PTT is on first; PTT taken to the other card for its leg, then back
enum { JOB_IDLE, JOB_TUNE, JOB_WAIT };
static struct {
	uint8_t phase, n, i;
	struct {
		char card;
		uint32_t id;
		bool group;
	} leg[2];
	char text[AB_MSG_LEN * 2 + 1];
	uint32_t since, serial;
	uint32_t sent_ms;	// the history's entry (its time): its delivery, a message to one player
	bool watch;
	uint8_t back;		// the pane PTT goes back to, 0xFF none
} job = { .back = 0xFFu };

static void job_end(void)
{
#if CONFIG_DUAL_WATCH
	if (job.back != 0xFFu)
		ui_dual_select(job.back);
#endif
	job.back = 0xFFu;
	job.phase = JOB_IDLE;
}

// The leg job.i: sent now on the card PTT is on, else PTT goes to its card first (JOB_TUNE)
static bool leg_start(uint32_t now)
{
	job.since = now;
	if (job.leg[job.i].card != ptt_card()) {
#if CONFIG_DUAL_WATCH
		if (job.back == 0xFFu)
			job.back = ui_st.dual.sel;
		ui_dual_select(job.leg[job.i].card == 'B');
		job.phase = JOB_TUNE;
		return true;
#else
		return false;
#endif
	}
	(void)ab_sms_result(&job.serial);
	if (!ui_svc_msg_send(job.leg[job.i].id, job.leg[job.i].group, job.text))
		return false;
	job.phase = JOB_WAIT;
	return true;
}

static void leg_next(uint32_t now)
{
	if (++job.i >= job.n || !leg_start(now))
		job_end();
}

bool ab_msg_borrowing(void)
{
	return job.back != 0xFFu;
}

void ab_msg_tick(uint32_t now_ms)
{
	switch (job.phase) {
	case JOB_TUNE: {
#if CONFIG_DUAL_WATCH
		// PTT on the leg's card: once the radio is on its channel, the message goes
		const radio_view_t *v = ui_view();
		const ui_dual_pane_t *p = &ui_st.dual.pane[job.leg[job.i].card == 'B'];
		if (ptt_card() == job.leg[job.i].card && v->ch.mode == RADIO_MODE_DMR && v->ch.rx_hz == p->rx_hz) {
			if (!leg_start(now_ms))
				leg_next(now_ms);
		} else if (now_ms - job.since >= TUNE_MS) {
			leg_next(now_ms);
		}
#endif
		break;
	}
	case JOB_WAIT: {
		uint32_t ser;
		uint8_t r = ab_sms_result(&ser);
		if (ser == job.serial) {
			if (now_ms - job.since >= DONE_MS)
				leg_next(now_ms);
			break;
		}
		job.serial = ser;
		if (r == AB_SMS_NONE)
			break;		// another event: ours is still to come
		if (job.watch && r == AB_SMS_DELIVERED)
			for (uint8_t k = 0; k < sent_n; k++)
				if (sent[k].ms == job.sent_ms && sent[k].to_one)
					sent[k].delivered = true;
		leg_next(now_ms);
		break;
	}
	default:
		break;
	}
}

bool ab_msg_send(void)
{
	static char msg[64];
	const ab_msg_dest_t *t = &ab_msg_to;
	card_t a, b;
	card_get('A', &a);
	card_get('B', &b);
	bool on_a = t->card != 'B', on_b = t->card != 'A';
	if (t->id == 0 || (on_a && !a.dmr) || (on_b && (!b.dmr || (t->card == 'X' ? t->id_b : t->id) == 0))) {
		ui_toast("Pas de texte en FM");
		return false;
	}
	const radio_view_t *v = ui_view();
	if (v->packet_deny != TXDENY_NONE && ((on_a && ptt_card() == 'A') || (on_b && ptt_card() == 'B'))) {
		ui_toast(ui_deny_text(v, v->packet_deny, msg, sizeof msg));
		return false;
	}
	// a send still going on another card: one at a time (a single one only watched for its delivery gives way)
	bool busy = job.phase == JOB_TUNE || (job.phase == JOB_WAIT && (job.i + 1u < job.n || job.back != 0xFFu)) ||
		    ab_pos_borrowing();	// the position has PTT on its card for a moment
	if (!(ui_svc_features() & UI_FEAT_SMS) || busy) {
		ui_toast("Pas envoyé : réessayer");
		return false;
	}
	memset(&job, 0, sizeof job);
	job.back = 0xFFu;
	snprintf(job.text, sizeof job.text, "%s", ab_msg_text);
	if (t->card == 'X') {
		char first = ptt_card();
		job.leg[0].card = first;
		job.leg[1].card = first == 'A' ? 'B' : 'A';
		for (int k = 0; k < 2; k++) {
			bool ka = job.leg[k].card == 'A';
			job.leg[k].id = ka ? t->id : t->id_b;
			job.leg[k].group = ka ? t->group : t->group_b;
		}
		job.n = 2;
	} else {
		job.leg[0].card = t->card;
		job.leg[0].id = t->id;
		job.leg[0].group = t->group;
		job.n = 1;
	}
	uint32_t now = hal_millis();
	if (!leg_start(now)) {
		job_end();
		ui_toast("Pas envoyé : réessayer");
		return false;
	}
	if (sent_n == AB_SENT_MAX)
		sent_n--;
	memmove(&sent[1], &sent[0], (size_t)sent_n * sizeof sent[0]);
	sent_n++;
	memset(&sent[0], 0, sizeof sent[0]);
	sent[0].ms = now;
	sent[0].card = t->card == 'X' ? 0 : t->card;
	const char *name = t->card == 'X' ? "A et B" : t->name;
	cut(sent[0].name, sizeof sent[0].name, name);
	snprintf(sent[0].text, sizeof sent[0].text, "%s", ab_msg_text);
	sent[0].to_one = job.n == 1 && !t->group;
	job.watch = sent[0].to_one;
	job.sent_ms = now;
	snprintf(msg, sizeof msg, "Message envoyé : %s", name);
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
		if ((ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_LONG) && ab_msg_max() < AB_MSG_LEN) {
			ui_toast("Pas de texte en FM");	// as the simulator: before anything is written
			return true;
		}
		if (ev->gesture == GESTURE_PRESS || (ev->gesture == GESTURE_LONG && sel == AB_QUICK_N)) {
			ab_msg_quick_edit = -1;	// held on "Ecrire un message" opens Ecrire too, as the simulator
			if (sel == AB_QUICK_N) {
				ab_msg_text[0] = '\0';
				ui_push(SCR_AB_ECRIRE, 0);
			} else {
				snprintf(ab_msg_text, sizeof ab_msg_text, "%s", ab_quick_get(sel));
				ui_push(SCR_AB_RELIRE, 0);
			}
		} else if (ev->gesture == GESTURE_LONG) {
			ab_msg_quick_edit = (int8_t)sel;
			snprintf(ab_msg_text, sizeof ab_msg_text, "%s", ab_quick_get(sel));
			ui_push(SCR_AB_ECRIRE, 0);
		}
		return true;
	case ACT_CONTEXT:
		if (ev->gesture == GESTURE_PRESS) {
			ab_msgs_from_texte = true;	// its Back lands on "Ecrire un message"
			ui_push(SCR_AB_MSGS, 0);
		}
		return true;
	case ACT_NAV_RIGHT:
		if (ev->gesture == GESTURE_PRESS)
			ui_go_apps(0);
		return true;
	default:
		return false;
	}
}

const ui_scr_def_t ab_texte_screen = {
	.name = "ab-texte", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
