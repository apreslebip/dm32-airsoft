// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// The flows of Après le bip's screens (CONFIG_AB_UI, core/ui/ab_*.c) on the UI simulator: each screen opens from Home
// by the keys the web simulator (dm32/index.html) uses, BACK leaves it, long BACK reaches Home, PTT transmits from it,
// and every screen is drawn at least once (one never drawn in a test can crash the radio).
#include <stdio.h>
#include <string.h>
#include "sim/ui_sim.h"
#include "ui/ui_app.h"
#include "ui/ui_svc.h"
#include "ui/ab_store.h"
#include "input/keyassign.h"
#include "input/input_engine.h"
#include "board.h"
#include "config.h"

typedef struct {
	const char *path;	// keys from Home
	const char *screen;	// the screen they reach
} flow_t;

static const flow_t flows[] = {
	{ "left", "ab-tiles" },
	{ "right", "ab-apps" },
	{ "ok", "ab-sousa" },
	{ "long:ok", "ab-listes" },
	{ "long:ok up up ok", "ab-notes" },
	{ "left ok", "ab-picker" },
	{ "4", "ab-nf" },
	{ "right 1", "ab-texte" },
	{ "right 1 ok", "ab-relire" },
	{ "right 2", "ab-equipe" },
	{ "right 3", "ab-cmd" },
	{ "right 3 down ok", "ab-cmdc" },
	{ "right 4", "ab-listes" },
	{ "right 5", "ab-partage" },
	{ "right 5 ok", "ab-partage2" },
	{ "right 6", "ab-copy" },
	{ "right 7", "ab-scope" },
	{ "right 8", "ab-reglages" },
	{ "ok ok", "ab-bpick" },
	{ "ok down ok", "ab-scanlist" },
	{ "left 3 ok", "ab-aqui" },
	{ "left 6 ok", "ab-nom" },
	{ "right 1 down down down down ok", "ab-ecrire" },
	{ "right 1 ctx", "ab-msgs" },
	{ "right 8 ok", "ab-squelch" },
	{ "right 8 down ok", "ab-discretc" },
	{ "right 8 down ok down ok", "ab-discret" },
	{ "right 8 down down ok", "ab-affichage" },
	{ "right 8 down down down ok", "ab-energie" },
	{ "right 8 down down down down ok", "ab-touches" },
	{ "right 8 down down down down down ok", "ab-identite" },
	{ "right 8 down down down down down down ok", "ab-langue" },
	{ "right 5 ok ok", "ab-partage3" },
	{ "right 5 ok ok ptt", "ab-envoi" },	// PTT sends the list
};

static int fails;

static bool go(const char *path, ui_app_status_t *st, char *err, size_t len)
{
	char buf[200];
	sim_reset(sim_geom_find("240x320i10x5"), SIM_MAP_M);	// the GD-77: left and right are P1 and P2, as on the DM-32
	snprintf(buf, sizeof buf, "%s", path);
	if (!sim_run(buf, err, len))
		return false;
	ui_app_status(st);
	return true;
}

// --- Side keys (Réglages > Touches): the key map the radio builds from Touches' settings (keyassign.c), pressed ---

// Offered as the radio offers them (ui_svc_storage.c; the stub offers none)
bool ui_svc_key_offered(uint8_t id, int32_t value)
{
	uint8_t k = (uint8_t)(id - UI_SET_KEY_FIRST);
	return id >= UI_SET_KEY_FIRST && id <= UI_SET_KEY_LAST && value >= 0 && value < KEYFN_COUNT &&
	       k / 2u < board.side_key_count && keyassign_allowed((uint8_t)value, (k & 1u) != 0);
}

// Side key k pressed (lng: held), sending what the key map built from the settings gives it
static bool side(uint8_t k, bool lng, char *err, size_t len)
{
	uint16_t slots[KEYASSIGN_SLOTS] = { 0 };
	keymap_entry_t map[INPUT_KEYS_MAX];
	for (uint8_t r = 0; r < KEYASSIGN_ROLES; r++) {
		int32_t p = ui_svc_setting_get((uint8_t)(UI_SET_KEY_FIRST + 2u * r)), h = ui_svc_setting_get((uint8_t)(UI_SET_KEY_FIRST + 2u * r + 1u));
		if (p != KEYFN_DEFAULT || h != KEYFN_DEFAULT) {
			keyassign_set(slots, r, false, (uint8_t)p);
			keyassign_set(slots, r, true, (uint8_t)h);
		}
	}
	keyassign_build(board.keymap, board.keymap_len, board.side_keys, board.side_key_count, slots, map);
	for (uint8_t i = 0; i < board.keymap_len; i++) {
		if (map[i].bit != board.side_keys[k])
			continue;
		input_event_t ev = { map[i].short_action, GESTURE_DOWN, 0 };
		if (map[i].raw_edges) {
			ui_app_key(&ev);
			if (!sim_run(lng ? "wait:1000" : "wait:100", err, len))
				return false;
			ev.gesture = GESTURE_UP;
		} else if (lng) {
			ev.action = map[i].long_action;
			ev.gesture = GESTURE_LONG;
		} else {
			ev.gesture = GESTURE_PRESS;
		}
		if (ev.action != ACT_NONE)
			ui_app_key(&ev);
		return sim_run("wait:300", err, len);
	}
	snprintf(err, len, "no side key %u", (unsigned)k + 1u);
	return false;
}

// A script with sk1 / sk2 / long:sk1 / long:sk2 for the side keys, from a fresh start and no function of ours set
static bool side_run(const char *script, char *err, size_t len)
{
	char buf[300];
	snprintf(buf, sizeof buf, "%s", script);
	sim_reset(sim_geom_find("240x320i10x5"), SIM_MAP_M);
	ab_pref_set(AB_PREF_SK1, 0);
	ab_pref_set(AB_PREF_SK2, 0);
	for (char *t = strtok(buf, " "); t != NULL; t = strtok(NULL, " ")) {
		bool lng = strncmp(t, "long:", 5) == 0;
		const char *n = lng ? t + 5 : t;
		bool ok = strcmp(n, "sk1") == 0 || strcmp(n, "sk2") == 0 ? side((uint8_t)(n[2] - '1'), lng, err, len) :
			  sim_run(t, err, len);
		if (!ok)
			return false;
	}
	return true;
}

#define TOUCHES	"right 8 down down down down ok"
static const char *const side_flows[] = {
	// never set: SK2 scans (the simulator's default), its press and its hold, never dual watch; SK1 the monitor
	"sk2 expect:scanning=1 expect:dual=0 sk2 expect:scanning=0 long:sk2 expect:scanning=1 expect:dual=0",
	"sk1 expect:scanning=0 expect:screen=home",
	// Touches: the key pressed is the one set, its own function doesn't run there; Puissance on SK2
	TOUCHES " sk2 expect:screen=ab-touches expect:scanning=0 expect:dual=0 down down down down ok "
		"expect:toast=SK2_:_Puissance long:back expect:power=4 sk2 expect:power=5 long:sk2 expect:power=6 "
		"expect:dual=0 expect:scanning=0",
	// Scan on SK1 (press and hold), SK2 left as it was
	TOUCHES " sk1 down down ok expect:toast=SK1_:_Scan long:back sk1 expect:scanning=1 long:sk1 expect:scanning=0 "
		"sk2 expect:scanning=1",
	// Ours: Noter on SK2, on its press and its hold; Rien on SK1
	TOUCHES " sk2 down down down down down down ok expect:toast=SK2_:_Noter long:back sk2 expect:toast=Noté "
		"wait:3000 long:sk2 expect:toast=Noté expect:dual=0",
	TOUCHES " down ok expect:toast=SK1_:_Rien long:back wait:5000 sk1 expect:toast=none expect:scanning=0 expect:screen=home",
	// Back on Touches, SK2 set to Puissance picks SK2 without changing the power
	TOUCHES " sk2 down down down down ok long:back " TOUCHES " sk2 long:sk2 expect:power=4 down ok expect:toast=SK2_:_Rien",
};

int main(int argc, char **argv)
{
	bool list = argc > 1 && strcmp(argv[1], "-v") == 0;
	char err[300], path[200];
	ui_app_status_t st;
	for (size_t i = 0; i < sizeof flows / sizeof flows[0]; i++) {
		const flow_t *f = &flows[i];
		if (!go(f->path, &st, err, sizeof err)) {
			printf("FAIL '%s': %s\n", f->path, err);
			fails++;
			continue;
		}
		if (list)
			printf("# '%s' -> %s\n", f->path, st.screen);
		if (strcmp(st.screen, f->screen) != 0) {
			printf("FAIL '%s': expected %s, got %s\n", f->path, f->screen, st.screen);
			fails++;
			continue;
		}
		uint8_t depth = st.depth;
		// Discret: the first key only lights the screen (ab_discret_wake), the second BACK leaves
		snprintf(path, sizeof path, strcmp(f->screen, "ab-discret") == 0 ? "%s back back" : "%s back", f->path);
		if (go(path, &st, err, sizeof err) && st.depth >= depth && strcmp(st.screen, f->screen) == 0) {
			printf("FAIL %s: BACK doesn't leave it\n", f->screen);
			fails++;
		}
		snprintf(path, sizeof path, "%s long:back", f->path);
		if (go(path, &st, err, sizeof err) && (st.depth != 0 || strcmp(st.screen, "home") != 0)) {
			printf("FAIL %s: long BACK doesn't reach Home (%s)\n", f->screen, st.screen);
			fails++;
		}
		// PTT transmits, except where the screen sends what it shows with it (a message, a list)
		bool sends = strcmp(f->screen, "ab-relire") == 0 || strcmp(f->screen, "ab-partage3") == 0;
		snprintf(path, sizeof path, "%s pttdown", f->path);
		if (!sends && go(path, &st, err, sizeof err) && sim_view()->state != RS_TX && sim_view()->state != RS_TX_DENIED) {
			printf("FAIL %s: PTT didn't transmit\n", f->screen);
			fails++;
		}
	}
	// Discret: dark (1 %); a key lights it at the set brightness on the same screen and does nothing else, dark again
	// after 1 s; Back held still reaches Home, with the light back
	static const char *const discret[] = {
		"right 8 down ok down ok expect:brightness_override=1",
		"right 8 down ok down ok down expect:brightness_override=0 expect:screen=ab-discret",
		"right 8 down ok down ok back expect:brightness_override=0 expect:screen=ab-discret",
		"right 8 down ok down ok down wait:600 expect:brightness_override=0 wait:600 "
			"expect:brightness_override=1 expect:screen=ab-discret",
		"right 8 down ok down ok down wait:600 up wait:600 expect:brightness_override=0 wait:600 "
			"expect:brightness_override=1",
		"right 8 down ok down ok long:back expect:screen=home expect:brightness_override=0",
		"right 8 down ok down ok down long:back expect:screen=home expect:brightness_override=0",
	};
	for (size_t i = 0; i < sizeof discret / sizeof discret[0]; i++)
		if (!go(discret[i], &st, err, sizeof err)) {
			printf("FAIL discret '%s': %s\n", discret[i], err);
			fails++;
		}
	for (size_t i = 0; i < sizeof side_flows / sizeof side_flows[0]; i++)
		if (!side_run(side_flows[i], err, sizeof err)) {
			printf("FAIL side keys '%s': %s\n", side_flows[i], err);
			fails++;
		}
	printf("abFlowTest: %zu flows, %d failures\n", sizeof flows / sizeof flows[0], fails);
	return fails != 0;
}
