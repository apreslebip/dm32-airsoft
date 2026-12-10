// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The card's settings on the radio (P1 on Home): the tiles of the channel in use, filled from the radio's view, and
// their keys as the simulator's parcours n°7 has them: Up / Down or 1-9 pick a tile, the knob changes its value, OK or
// P1 opens its choice (the channel, who to talk to), Back returns Home. Values the radio can't change from here yet
// say so
#include <stdio.h>
#include <string.h>
#include "ab_tiles.h"
#include "ui_nav.h"
#include "ui_screens.h"

static uint8_t sel;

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
	add(m, "Son PTT", "Non");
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
#endif
		else
			ui_toast("Pas encore sur la radio");
		return true;
	}
	if ((ev->action == ACT_SELECT || ev->action == ACT_NAV_LEFT) && ev->gesture == GESTURE_PRESS) {
		const char *t = label();
		if (strcmp(t, "Canal") == 0)
			ui_push(SCR_AB_PICKER, 0);
		else if (strcmp(t, "Puiss.") == 0)
			radio_req_power(1);
#if CONFIG_DMR
		else if (strcmp(t, "Mode") == 0)
			(void)ui_svc_mode(ui_view()->ch.mode == RADIO_MODE_DMR ? RADIO_MODE_FM : RADIO_MODE_DMR);
#endif
		else if (strcmp(t, "A qui") == 0 || strcmp(t, "Interv.") == 0)
			ui_push(SCR_AB_AQUI, 0);
		else if (strcmp(t, "Nom") == 0)
			ui_push(SCR_AB_NOM, 0);
		else
			ui_toast("Molette pour changer");
		return true;
	}
	return false;
}

const ui_scr_def_t ab_tiles_screen = {
	.name = "ab-tiles", .flags = SF_FIELD, .key = key, .draw = draw, .enter = enter,
};
