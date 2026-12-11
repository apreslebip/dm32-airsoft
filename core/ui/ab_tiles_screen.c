// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The card's settings on the radio (P1 on Home): the tiles of the channel in use, filled from the radio's view, and
// their keys as the simulator's parcours n°7 has them: Up / Down or 1-9 pick a tile, the knob changes its value, OK or
// OK opens its choice (the channel, who to talk to), Back returns Home. Tons: the knob steps OFF, 67.0 ... 123.0 (a
// temporary change of both tones, radio_req_tone); Interv. swaps timeslot 1 / 2 and Couleur steps the color code 0-15
// the same way (radio core, temporary). Fréq.: OK types
// the frequency in the tile itself, six digits (* erases, Back cancels); in the radio's bands it goes on the channel
// (written to it, as Nom) or the VFO, else "Hors bande". Son PTT: the knob turns the card's start sound on or off
// (kept, AB_PREF_PTT_SOUND_OFF) and plays it when on; ab_ptt_sound plays it at PTT
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ab_hooks.h"
#include "ab_store.h"
#include "ab_tiles.h"
#include "board.h"
#include "codeplug/codeplug.h"
#include "ui_nav.h"
#include "ui_screens.h"
#include "ui_svc.h"

static uint8_t sel;
static bool fedit;		// the frequency is being typed in its tile
static char fe[7];		// the digits typed

// The card PTT and the tiles are on: 1 for B (selected in the dual watch), else 0 for A
static uint8_t card_b(void)
{
#if CONFIG_DUAL_WATCH
	return ui_st.dual.on && ui_st.dual.sel ? 1u : 0u;
#else
	return 0u;
#endif
}

static bool sound_on(uint8_t b)
{
	return !(ab_pref_get(AB_PREF_PTT_SOUND_OFF) & (1u << b));
}

static void sound_play(uint8_t b)
{
#if CONFIG_BEEP
	ui_svc_beep(b ? UI_BEEP_TICK_LOW_TWICE : UI_BEEP_TICK_HIGH);
#else
	(void)b;
#endif
}

void ab_ptt_sound(const input_event_t *ev)
{
	if (ev->action != ACT_PTT || ev->gesture != GESTURE_DOWN || ab_discret_up())
		return;		// discreet: no sound
	uint8_t b = card_b();
	if (sound_on(b))
		sound_play(b);
}

static void set(char *d, size_t n, const char *s)
{
	snprintf(d, n, "%s", s != NULL ? s : "");
}

static void add(ab_tiles_t *m, const char *label, const char *value)
{
	ab_tile_t *t = &m->t[m->n++];
	set(t->label, sizeof t->label, label);
	set(t->value, sizeof t->value, value);
}

static const char *hint(const char *label)
{
	static const char *const h[][2] = {
		{ "Canal", "Le canal dans la liste" }, { "Puiss.", "Puissance d'emission" }, { "Tons", "CTCSS : 885 = 88.5" },
		{ "Nom", "Nom du canal" }, { "Fréq.", "6 chiffres, en MHz" }, { "Mode", "FM ou DMR" },
		{ "A qui", "Qui reçoit la voix" }, { "Interv.", "Intervalle du groupe" },
		{ "Couleur", "Code couleur du réseau" }, { "Son PTT", "Dans ton casque" },
	};
	for (size_t i = 0; i < sizeof h / sizeof h[0]; i++)
		if (strcmp(h[i][0], label) == 0)
			return h[i][1];
	return "";
}

static void model(const radio_view_t *v, ab_tiles_t *m)
{
	memset(m, 0, sizeof *m);
#if CONFIG_DUAL_WATCH
	m->card = ui_st.dual.on && ui_st.dual.sel ? 'B' : 'A';
#else
	m->card = 'A';
#endif
	bool dmr = false;
#if CONFIG_DMR
	dmr = v->ch.mode == RADIO_MODE_DMR;
#endif
	snprintf(m->head, sizeof m->head, "%s · %s", v->vfo ? "VFO" : v->zone_name, dmr ? "DMR" : "FM");
	set(m->name, sizeof m->name, v->ch.name);
	snprintf(m->freq, sizeof m->freq, "%lu.%03lu", (unsigned long)(v->ch.rx_hz / 1000000u),
		 (unsigned long)(v->ch.rx_hz / 1000u % 1000u));
	snprintf(m->freq_sub, sizeof m->freq_sub, "%02lu", (unsigned long)(v->ch.rx_hz / 10u % 100u));
	char b[AB_TEXT_MAX];
	snprintf(b, sizeof b, "CH %02u", (unsigned)(v->zone_pos + 1u));
	add(m, "Canal", b);
	add(m, "Puiss.", ui_power_name(v->power, v->ch.tx_hz));
#if CONFIG_DMR
	if (dmr) {
		if (v->dmr.target_name[0])
			add(m, "A qui", v->dmr.target_name);
		else {
			snprintf(b, sizeof b, "TG %lu", (unsigned long)v->dmr.target_id);
			add(m, "A qui", b);
		}
		snprintf(b, sizeof b, "%u", (unsigned)v->ch.timeslot);
		add(m, "Interv.", b);
		snprintf(b, sizeof b, "CC %u", (unsigned)v->ch.color_code);
		add(m, "Couleur", b);
	} else
#endif
	{
		if (v->ch.tx_tone.type == TONE_CTCSS)
			snprintf(b, sizeof b, "CT %u.%u", v->ch.tx_tone.value / 10u, v->ch.tx_tone.value % 10u);
		else
			set(b, sizeof b, "CT OFF");
		add(m, "Tons", b);
	}
	add(m, "Nom", v->ch.name);
	add(m, "Fréq.", m->freq);
	set(m->t[m->n - 1].vsub, sizeof m->t[0].vsub, m->freq_sub);
	add(m, "Mode", dmr ? "DMR" : "FM");
	add(m, "Son PTT", sound_on(card_b()) ? "Oui" : "Non");
	if (fedit) {
		ab_tile_t *t = &m->t[m->n - 3];		// Fréq.: the digits typed
		set(t->value, sizeof t->value, fe);
		t->vsub[0] = '\0';
		t->edit = m->edit = true;
	}
	if (sel >= m->n)
		sel = (uint8_t)(m->n - 1u);
	m->sel = sel;
	set(m->hint, sizeof m->hint, hint(m->t[sel].label));
}

static void draw(void)
{
	static ab_tiles_t m;
	model(ui_view(), &m);
	ab_tiles_draw(&m);
}

static void enter(void)
{
	sel = 0;
	fedit = false;
}

// The Tons tile's values, as the simulator steps them
static const uint16_t TONES[] = { 0, 670, 719, 770, 885, 1000, 1230 };
#define TONES_N	(sizeof TONES / sizeof TONES[0])

static void tone_step(int8_t d)
{
	const radio_view_t *v = ui_view();
	uint16_t cur = v->ch.tx_tone.type == TONE_CTCSS ? v->ch.tx_tone.value : 0u;
	int i = -1;
	for (int k = 0; k < (int)TONES_N; k++)
		if (TONES[k] == cur)
			i = k;
	i = (i + d + (int)TONES_N) % (int)TONES_N;	// a tone off the list: as the simulator, from before the first
	subtone_t t = { .type = TONES[i] ? TONE_CTCSS : TONE_NONE, .value = TONES[i] };
	radio_req_tone(RADIO_TONE_BOTH, t);
}

// The six digits typed: the frequency on the channel (written to it) or the VFO, in the radio's bands
static void freq_done(void)
{
	static char msg[24];
	static channel_t ch;	// static: not on the UI task's stack
	uint32_t hz = (uint32_t)strtoul(fe, NULL, 10) * 1000u;
	fedit = false;
	if (!board_in_band(hz, false)) {
		ui_toast("Hors bande");
		return;
	}
	const radio_view_t *v = ui_view();
	if (v->vfo) {
		radio_req_vfo_set(hz);
	} else {
		uint16_t num = v->channel_number;
		if (num == 0 || !codeplug_channel(num, &ch)) {
			ui_toast("Canal introuvable");
			return;
		}
		int32_t off = (int32_t)(ch.tx_hz - ch.rx_hz);	// a repeater's offset stays
		ch.rx_hz = hz;
		ch.tx_hz = (uint32_t)((int32_t)hz + off);
		if (!board_in_band(ch.tx_hz, true))
			ch.tx_hz = hz;
		if (!ui_svc_write_channel(num, &ch, num)) {
			ui_toast("Ecriture en cours : réessayer");
			return;
		}
	}
	snprintf(msg, sizeof msg, "Fréquence %.3s.%.3s", fe, fe + 3);
	ui_toast(msg);
}

// Keys while the frequency is typed in its tile: digits, * erases, Back cancels; nothing else
static bool key_fedit(const input_event_t *ev)
{
	bool press = ev->gesture == GESTURE_PRESS;
	if (ev->action >= ACT_DIGIT_0 && ev->action <= ACT_DIGIT_9) {
		size_t n = strlen(fe);
		if (press && n < 6) {
			fe[n] = (char)('0' + (ev->action - ACT_DIGIT_0));
			fe[n + 1] = '\0';
			if (n + 1 == 6)
				freq_done();
		}
		return true;
	}
	if (ev->action == ACT_QUICK) {
		if (press && fe[0])
			fe[strlen(fe) - 1] = '\0';
		return true;
	}
	if (ev->action == ACT_BACK) {
		if (press)
			fedit = false;
		return press;		// held: Home, as everywhere
	}
	return ev->action != ACT_PTT && ev->action != ACT_MONITOR;
}

// OK on Puiss.: the next level, said as the simulator's three (the board's levels spread over basse / moyenne / haute)
static void power_next(void)
{
	static const char *const word[3] = { "basse", "moyenne", "haute" };
	static char msg[24];
	int n = board.power_count;
	radio_req_power(1);
	if (n <= 0)
		return;
	int next = (ui_view()->power + 1) % n;
	snprintf(msg, sizeof msg, "Puissance %s", word[next * 3 / n]);
	ui_toast(msg);
}

// The selected tile's label
static const char *label(void)
{
	static ab_tiles_t m;
	model(ui_view(), &m);
	return m.t[sel].label;
}

static bool key(const input_event_t *ev)
{
	static ab_tiles_t m;
	if (fedit)
		return key_fedit(ev);
	model(ui_view(), &m);
	bool press = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT;
	if (ev->action >= ACT_DIGIT_1 && ev->action <= ACT_DIGIT_9 && ev->gesture == GESTURE_PRESS) {
		uint8_t n = (uint8_t)(ev->action - ACT_DIGIT_1);
		if (n < m.n)
			sel = n;
		return true;
	}
	if ((ev->action == ACT_NAV_DOWN || ev->action == ACT_NAV_UP) && press) {
		sel = (uint8_t)((sel + (ev->action == ACT_NAV_DOWN ? 1u : m.n - 1u)) % m.n);
		return true;
	}
	if (ev->action == ACT_ENC_STEP) {
		int8_t d = ev->value > 0 ? 1 : -1;
		const char *t = label();
		if (strcmp(t, "Canal") == 0)
			radio_req_channel_step(d);
		else if (strcmp(t, "Puiss.") == 0)
			radio_req_power(d);
#if CONFIG_DMR
		else if (strcmp(t, "Mode") == 0)
			(void)ui_svc_mode(ui_view()->ch.mode == RADIO_MODE_DMR ? RADIO_MODE_FM : RADIO_MODE_DMR);
		else if (strcmp(t, "A qui") == 0)
			(void)ui_talk_step(d);
		else if (strcmp(t, "Interv.") == 0)
			(void)ui_svc_dmr_timeslot(ui_view()->ch.timeslot == 2 ? 1u : 2u);
		else if (strcmp(t, "Couleur") == 0)
			(void)ui_svc_dmr_color_code((uint8_t)((ui_view()->ch.color_code + 16u + (unsigned)d) % 16u));
#endif
		else if (strcmp(t, "Tons") == 0)
			tone_step(d);
		else if (strcmp(t, "Son PTT") == 0) {
			uint8_t b = card_b();
			ab_pref_set(AB_PREF_PTT_SOUND_OFF, (uint8_t)(ab_pref_get(AB_PREF_PTT_SOUND_OFF) ^ (1u << b)));
			if (sound_on(b))
				sound_play(b);
		} else
			ui_toast("OK pour modifier");		// Nom, Fréq.: typed, not turned
		return true;
	}
	if (ev->action == ACT_SELECT && ev->gesture == GESTURE_PRESS) {	// only OK opens (P1 does nothing here)
		const char *t = label();
		if (strcmp(t, "Canal") == 0)
			ui_push(SCR_AB_PICKER, 0);
		else if (strcmp(t, "Puiss.") == 0)
			power_next();
#if CONFIG_DMR
		else if (strcmp(t, "Mode") == 0)
			(void)ui_svc_mode(ui_view()->ch.mode == RADIO_MODE_DMR ? RADIO_MODE_FM : RADIO_MODE_DMR);
#endif
		else if (strcmp(t, "A qui") == 0 || strcmp(t, "Interv.") == 0)
			ui_push(SCR_AB_AQUI, 0);
		else if (strcmp(t, "Nom") == 0)
			ui_push(SCR_AB_NOM, 0);
		else if (strcmp(t, "Fréq.") == 0) {
			fe[0] = '\0';
			fedit = true;
		} else
			ui_toast("Molette pour changer");
		return true;
	}
	return false;
}

const ui_scr_def_t ab_tiles_screen = {
	.name = "ab-tiles", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
