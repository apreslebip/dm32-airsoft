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
#include "ui/ab_hooks.h"
#include "ui/ab_home_radio.h"
#include "codeplug/codeplug.h"
#include "ui/ui_nav.h"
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
	{ "ok down ok", "ab-bpick" },		// Sous A opens on Rien (nothing under A)
	{ "ok up ok", "ab-scanlist" },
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
	{ "right 8 down down down down down ok up ok", "ab-idnom" },	// Up from the first roles: the name
	{ "right 8 down down down down down down ok", "ab-langue" },
	{ "right 5 ok ok", "ab-partage3" },
	{ "right 5 ok ok ptt", "ab-envoi" },	// PTT sends the list
	{ "zoneoffer:1234 ctx", "ab-recu" },	// another radio's list: its banner opens Reçu par radio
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

// --- Side keys (Réglages > Touches): the key map the radio builds (ui_svc_storage.c key_apply: the codeplug's
// quick-key slots, here the sim's key settings, then SK1 / SK2 from our prefs), pressed ---

// Our prefs as the settings store keeps them across a power cycle (ui_svc_ab_store.c on the radio)
static uint8_t kept_prefs[AB_PREF_COUNT];
void ab_store_pref_hook(ab_pref_t p, uint8_t v)
{
	kept_prefs[p] = v;
}
void ab_store_load_hook(void)
{
	ab_store_take_prefs(kept_prefs, AB_PREF_COUNT);
}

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
	ab_keys_map(map, board.keymap_len);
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

// A codeplug whose quick-key slots give SK1 and SK2 the stock functions: dual watch, monitor
static void stock_slots(void)
{
	ui_svc_setting_set(UI_SET_KEY_FIRST, KEYFN_DUAL_WATCH);
	ui_svc_setting_set(UI_SET_KEY_FIRST + 1, KEYFN_DUAL_WATCH);
	ui_svc_setting_set(UI_SET_KEY_FIRST + 2, KEYFN_MONITOR);
	ui_svc_setting_set(UI_SET_KEY_FIRST + 3, KEYFN_DUAL_WATCH);
}

// A script with sk1 / sk2 / long:sk1 / long:sk2 for the side keys, from a fresh start and no function of ours set.
// reboot: a power cycle (the prefs read again from the settings store); cpstock: a CPS writes stock_slots;
// cpreload: the codeplug settings area rewritten under the store (ab_store_reload)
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
		bool ok = true;
		if (strcmp(t, "reboot") == 0) {
			sim_reset(sim_geom_find("240x320i10x5"), SIM_MAP_M);
			ab_store_reload();
		} else if (strcmp(t, "cpstock") == 0) {
			stock_slots();
		} else if (strcmp(t, "cpreload") == 0) {
			ab_store_reload();
		} else {
			ok = strcmp(n, "sk1") == 0 || strcmp(n, "sk2") == 0 ? side((uint8_t)(n[2] - '1'), lng, err, len) :
			     sim_run(t, err, len);
		}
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
	TOUCHES " sk2 down down down down down down ok expect:toast=SK2_:_Noter long:back sk2 expect:toast=Pas_de_fréquence "
		"wait:3000 long:sk2 expect:toast=Pas_de_fréquence expect:dual=0",
	// ... only on what the scan stopped on: noted, the scan goes on
	TOUCHES " sk1 down down down down down down ok long:back sk2 wait:500 fmrx sk1 expect:toast=Noté "
		"expect:scanning=1",
	// Couper widget (SK2): none, then the sound of the scan's widget cut and back, the scan keeps running
	TOUCHES " sk2 down down down down down down down ok long:back sk2 expect:toast=Pas_de_widget ",
	TOUCHES " down ok expect:toast=SK1_:_Rien long:back wait:5000 sk1 expect:toast=none expect:scanning=0 expect:screen=home",
	// Back on Touches, SK2 set to Puissance picks SK2 without changing the power
	TOUCHES " sk2 down down down down ok long:back " TOUCHES " sk2 long:sk2 expect:power=4 down ok expect:toast=SK2_:_Rien",
	// Kept: Puissance on SK2 after a power cycle, press and hold, and stock slots from a CPS never win over it
	TOUCHES " sk2 down down down down ok long:back reboot expect:power=4 sk2 expect:power=5 long:sk2 expect:power=6 "
		"expect:dual=0",
	TOUCHES " sk2 down down down down ok long:back cpstock sk2 expect:power=5 long:sk2 expect:power=6 expect:dual=0 "
		"cpreload sk2 expect:power=7 reboot cpstock cpreload long:sk2 expect:power=5 expect:dual=0 "
		"sk1 expect:dual=0 long:sk1 expect:dual=0",
	// Never set, stock slots: still the defaults (SK2 Scan, SK1 the monitor), never dual watch
	"cpstock sk2 expect:scanning=1 expect:dual=0 long:sk2 expect:scanning=0 expect:dual=0 sk1 expect:dual=0",
	// Ours kept too: Noter on SK2 after a power cycle and a CPS write
	TOUCHES " sk2 down down down down down down ok long:back reboot cpstock sk2 expect:toast=Pas_de_fréquence expect:dual=0",
	// ours run on Home only: from Apps, Noter says nothing and nothing opens
	TOUCHES " sk2 down down down down down down ok long:back right sk2 expect:screen=ab-apps expect:toast=none",
	// Ecrire msg: Ecrire (refused in FM) (Texte under it, Back returns there)
	TOUCHES " sk2 down down down down down down down down ok long:back sk2 expect:screen=ab-ecrire "
		"back expect:screen=ab-texte",
	// the monitor key: one word
	"sk1 expect:toast=Monitor",
};

// Home's keys as the simulator's key() has them (case 'home'), each from a fresh start (sk1 / sk2: the side keys)
static const char *const home_keys[] = {
	// Down held: Sous A, nothing else (no channel step, no A/B)
	"expect:pos=3 long:down expect:screen=ab-sousa expect:pos=3",
	"sk2 expect:scanning=1 long:down expect:screen=ab-sousa expect:scanning=1",
	// # held locks and unlocks; a key while locked: "Verrouillé"; * held is not the lock; the bar says how
	"long:ctx expect:locked=1 expect:toast=Clavier_verrouillé ok expect:screen=home "
		"expect:toast=Verrouillé wait:3000 long:quick expect:locked=1 long:ctx expect:locked=0 "
		"expect:toast=Déverrouillé",
	"long:quick expect:locked=0 expect:screen=home",
	// #: the messages, never the radio's actions
	"ctx expect:screen=ab-msgs back expect:screen=home",
	// *: no widget; the widget's sound cut and back, never the radio's Quick menu
	"quick expect:toast=Pas_de_widget expect:screen=home",
	"sk2 quick expect:toast=Son_du_widget_coupé expect:screen=home quick expect:toast=Son_du_widget_remis",
	// Back: nothing to do, the scan goes on and no radio toast
	"sk2 wait:3000 back expect:scanning=1 expect:toast=none expect:screen=home",
	// P1 held: the next list; P2 held: the new frequency wizard
	"long:left expect:toast=Liste expect:screen=home",
	"long:right expect:screen=ab-nf",
	// SK1 during a call on A: its caller alone, in amber on Home; Back: the group again
	"rx:1234,9,g sk1 expect:toast=Appel_privé expect:talk=1234 expect:hearall=0 rxend wait:3000 "
		"back expect:toast=Retour_au_groupe",
	// the caller alone goes back to the group 20 s after the last private exchange, heard or sent; Home says so
	"rx:1234,9,g sk1 rxend wait:15000 expect:talk=1234 wait:6000 expect:talk=3100 expect:toast=Retour_au_groupe",
	"rx:1234,9,g sk1 rxend wait:15000 pttdown wait:500 pttup wait:15000 expect:talk=1234 wait:6000 expect:talk=3100",
	// ... away from Home without a word
	"rx:1234,9,g sk1 rxend right expect:screen=ab-apps wait:21000 expect:talk=3100 expect:toast=none",
	// A message waits silently
	"msg:1234,Salut expect:beeps=0",
	// Discret on SK1 (Touches): the same key doesn't leave, even dark, nor Back short; only Back held
	"right 8 down down down down ok down down down ok long:back sk1 expect:screen=ab-discret wait:2000 sk1 "
		"expect:screen=ab-discret back expect:screen=ab-discret long:back expect:screen=home "
		"expect:toast=Discret_coupé",
	"right 8 down ok down ok long:back expect:screen=home expect:toast=Discret_coupé",
	// *: B's sound cut while PTT is on A (the speaker silent during its calls), then back
	"receivers:2 ok down ok ok expect:dual=1 expect:sel=A quick expect:toast=Son_du_widget_coupé rxb:1234,9,g expect:voloverride=0 "
		"rxbend expect:voloverride=-1 quick expect:toast=Son_du_widget_remis",
	// the scan stopped on a signal: * skips it; ▲▼ give PTT back to A and to the scan
	"sk2 wait:500 fmrx quick expect:toast=Ignoré expect:screen=home",
	// SK1 off a call keeps its own function (the monitor): no private call
	"sk1 expect:talk=3100",
};

// What Home (or the call screen) shows after a script: the models ab_home.c and ab_call.c draw
static ab_home_t hm;
static ab_call_t cm;
static bool call_up;

static bool shown(const char *script, char *err, size_t len)
{
	if (!side_run(script, err, len))
		return false;
	ab_home_from_view(ui_view(), &ui_st, &hm);
	call_up = ab_call_from_view(ui_view(), &ui_st, &cm);
	return true;
}

static void home_checks(void)
{
	char err[300];
	struct { const char *script; bool ok; } r[16];
	int n = 0;
	// the key lock's bar: one item, "# Maintenir : deverr."
	r[n].script = "long:ctx";
	r[n].ok = shown(r[n].script, err, sizeof err) && strcmp(hm.bar_left_key, "#") == 0 && hm.bar_right_key[0] == 0;
	n++;
	// a call on A: the receive screen offers SK1, the caller alone
	r[n].script = "rx:1234,9,g";
	r[n].ok = shown(r[n].script, err, sizeof err) && call_up && cm.rx && strcmp(cm.key2, "SK1") == 0 &&
		  strstr(cm.act2, " seul") != NULL;
	n++;
	// the caller alone: amber on Home, "Privé avec <name>", and on the transmit screen
	r[n].script = "rx:1234,9,g sk1 rxend wait:3000";
	r[n].ok = shown(r[n].script, err, sizeof err) && hm.a.amber && strncmp(hm.a.to, "Privé avec ", 12) == 0;
	n++;
	r[n].script = "rx:1234,9,g sk1 rxend wait:3000 pttdown";
	r[n].ok = shown(r[n].script, err, sizeof err) && call_up && !cm.rx && cm.amber &&
		  strncmp(cm.to, "Privé avec ", 12) == 0;
	n++;
	// the group: "Public sur <TALKGROUP>" in the third line, its first word dim
	r[n].script = "";
	r[n].ok = shown(r[n].script, err, sizeof err) && !hm.a.amber && strcmp(hm.a.to_em, "Public") == 0 &&
		  strncmp(hm.a.to, " sur ", 5) == 0 && strcmp(hm.a.to + 5, hm.a.big) == 0;
	n++;
	// nothing under A: B's place says how to add one, the team card is there without positions
	r[n].script = "";
	r[n].ok = shown(r[n].script, err, sizeof err) && !hm.has_b && hm.add_slot && hm.has_team && hm.team_n == 0;
	n++;
	r[n].script = "sk2";
	r[n].ok = shown(r[n].script, err, sizeof err) && hm.has_b && !hm.add_slot;
	n++;
	// a message in A's card
	r[n].script = "msg:1234,Salut";
	r[n].ok = shown(r[n].script, err, sizeof err) && strcmp(hm.a.msg, "Salut") == 0;
	n++;
	// the scan stopped on a signal: P1 Noter, ▼ Prendre; ▼ takes PTT there, the scan's card large
	r[n].script = "sk2 wait:500 fmrx";
	r[n].ok = shown(r[n].script, err, sizeof err) && strcmp(hm.bar_right_key, "▼") == 0 &&
		  strcmp(hm.bar_right, "Prendre") == 0 && strcmp(hm.bar_left, "Noter") == 0;
	n++;
	r[n].script = "sk2 wait:500 fmrx down";
	r[n].ok = shown(r[n].script, err, sizeof err) && hm.has_b && hm.b.kind == AB_CARD_SCAN && hm.b.expanded &&
		  !hm.a.expanded && strcmp(hm.bar_right, "Menu") == 0 && strcmp(hm.bar_left, "Noter") == 0;
	n++;
	for (int i = 0; i < n; i++)
		if (!r[i].ok) {
			printf("FAIL home model '%s'\n", r[i].script);
			fails++;
		}
}

// --- Lists, tiles, new frequency, sharing, scan list, pickers: what each does, as the simulator ---
#define DUAL_B	"ok down ok down ok down expect:dual=1 expect:sel=B "	// dual watch on (B a DMR channel), B selected
static const char *const list_flows[] = {
	// P2 from an app or a sub-screen: Apps replaces it (Home under it), the app left focused; Back is Home
	"right 7 right expect:screen=ab-apps expect:depth=1 back expect:screen=home",
	"right 8 ok right expect:screen=ab-apps expect:depth=1 right expect:screen=home expect:depth=0",
	"left ok right expect:screen=ab-apps expect:depth=1 back expect:screen=home",
	"right 2 right expect:screen=ab-apps expect:depth=1 down expect:screen=ab-apps",
	// P2 held: A's frequency at its name (step 3) with the first list ticked; Notes > Ranger ticks the second
	"long:right expect:screen=ab-nf right right expect:screen=ab-nf",
	// Mode discret opens on Normal off, and Touches on its first row
	"right 8 down ok expect:screen=ab-discretc",
	// Listes: Toutes as the simulator (Home, nothing changed), a list on A
	"long:ok up ok expect:screen=home expect:toast=Liste_Toutes expect:zone=0 expect:pos=3",
	"long:ok down ok expect:screen=home expect:zone=1 expect:pos=1 expect:toast=Liste_Simplex",
	"note3 long:ok up up ok expect:screen=ab-notes",
	// ... on B when B is selected, as the sub-title says: B's zone, A's stays
	DUAL_B "long:ok down down ok expect:screen=home expect:bzone=2 expect:azone=0 expect:toast=Liste_Hotspots",
	// Nouvelle fréq.: the first list ticked at step 5, the save goes there
	"4 4 6 0 0 6 right ok ok ok down down down ok expect:screen=home expect:toast=446.006_enregistré",
	// the knob on a DMR channel: who voice goes to (A qui's list), never the channel
	"enc+ expect:pos=3 expect:screen=home expect:talk=91",
	// Nouvelle fréq. in DMR: Mode ? then the color code (typed) and the timeslot (P2), the channel saved in DMR
	"4 3 8 2 5 0 right ok expect:screen=ab-nf right 1 2 ok right down down down ok expect:screen=home "
		"expect:toast=438.250_enregistré",
	// ... FM: Mode ? (P1) then the CTCSS; Back from the CTCSS goes back to Mode ?
	"4 4 6 0 0 6 right ok left 8 8 5 back ok ok down down down ok expect:screen=home expect:toast=446.006_enregistré",
	// B · canal: OK validates, no toast once the watch runs
	"ok down ok ok expect:dual=1 expect:screen=home expect:toast=none",
	// Scan list: every row scans beside A, which keeps its channel and PTT: A's own list, another list, every list,
	// the band
	"ok up ok ok expect:scanning=1 expect:scansrc=zone0 expect:zone=0 expect:take=0 expect:screen=home",
	"ok up ok down ok expect:scanning=1 expect:scansrc=zone1 expect:zone=0 expect:screen=home",
	"ok up ok up ok expect:scanning=1 expect:scansrc=all expect:zone=0 expect:toast=Scan_·_Toutes",
	"ok up ok up up ok expect:scanning=1 expect:scansrc=band expect:zone=0 expect:toast=Scan_·_Bande",
	// ... the hit: ▼ Prendre arms the radio's PTT on it, ▲ gives it back to A
	"ok up ok down ok wait:500 fmrx down expect:take=1 up expect:take=0",
	// Lot FW-2: Tiles (P1 does nothing, OK on Puiss. says the level), Texte (OK held on Ecrire opens it; Back from
	// Relire lands on the first row, from Messages on Ecrire), Messages (* on an empty list), Scope's toast, Emission's TOT
	"left left expect:screen=ab-tiles",
	"left 2 ok expect:toast=Puissance_ expect:screen=ab-tiles",
	"right 1 down down down down long:ok expect:screen=ab-ecrire",
	"right 1 down down down down ok 2 ok expect:screen=ab-relire back ok expect:screen=ab-relire",
	"right 1 ctx back ok expect:screen=ab-ecrire",
	"right 1 ctx quick expect:toast=Message_effacé expect:screen=ab-msgs",
	"right 7 enc+ ok expect:toast=A_sur_446.094 expect:screen=home",
	"right 3 ok expect:screen=ab-cmd expect:toast=Pas_de_position_GPS",
	// Tiles, Fréq.: typed in the tile (* erases, Back cancels), written to the channel, refused out of the bands
	"left 7 ok 4 quick back expect:screen=ab-tiles 4 3 8 expect:writes=0 expect:screen=ab-tiles",
	"left 7 ok 4 3 8 5 0 0 expect:toast=Fréquence_438.500 expect:screen=ab-tiles expect:writes=1",
	"left 7 ok 9 9 9 0 0 0 expect:toast=Hors_bande expect:writes=0 7 expect:screen=ab-tiles",
	// Tons (an FM channel): the knob changes both tones for now
	"left ok up up ok expect:temporary=0 left 3 enc+ expect:temporary=1",
	// Son PTT: on by default, A one high tick at PTT, B two low ones; off on the tile, none
	"back expect:beep=0 ptt expect:beep=5",
	DUAL_B "ptt expect:beep=6",
	"left 9 enc+ back expect:beep=0 ptt expect:beep=0",
	"left 9 enc+ enc+ expect:beep=5 back",
	// Partager: the quick messages go as a texts record; B, and both one after the other, the selection given back
	"right 5 down down down ok ok ptt expect:screen=ab-envoi wait:2000 expect:screen=home expect:zs_texts=1 "
		"expect:toast=Messages_rapides_envoyé",
	// Reçu par radio: a list P1 imports (the one sent before, replaced), Back ignores; quick messages replace ours
	"zoneoffer:1234 ctx expect:screen=ab-recu left expect:screen=home expect:zs_imports=1",
	"zoneoffer:1234 ctx back expect:screen=home expect:toast=Ignoré expect:zs_imports=0",
	"zoneoffer:1234,t ctx expect:screen=ab-recu left expect:screen=home expect:toast=Messages_rapides_remplacés",
	// Notes and Nouvelle fréq. with B selected: B goes to its VFO on the frequency
	"note3 " DUAL_B "long:ok up up ok expect:screen=ab-notes ok expect:screen=home expect:toast=B_sur_446.031 "
		"expect:sel=B",
	DUAL_B "4 4 6 0 0 6 left expect:screen=home expect:toast=B_sur_446.006 expect:sel=B",
	// Tiles on a DMR channel: the knob on Interv. and Couleur changes them for now
	"left 4 enc+ expect:temporary=1",
	"left 5 enc+ expect:temporary=1",
	DUAL_B "down expect:sel=A right 5 ok down ok ptt expect:screen=ab-envoi wait:2000 expect:screen=home "
		"expect:zs_sends=1 expect:sel=A expect:toast=Local_repeaters_envoyé",
	DUAL_B "right 5 ok down down ok ptt wait:2500 expect:screen=home expect:zs_sends=2 expect:sel=B",
	// Sous A › Canal: a B set before comes back at once (its name said), the list the first time. Last: the B set
	// is kept for the rest of the run
	DUAL_B "ok down down ok expect:dual=0 ok down ok expect:dual=1 expect:screen=home expect:toast=B_·",
	// B · canal opens on the B set last (the picker, B on): Back returns to Sous A
	"ok down ok expect:dual=1 ok ok expect:screen=ab-bpick back expect:screen=ab-sousa",
};

// Nouvelle fréq. in DMR: the channel saved in DMR with the color code typed and the timeslot picked, without a
// talkgroup of its own; on A, Home shows its name and "CC 12 · INT 2" (a channel out of the mission), the transmit
// screen too, without the arrow
static void nf_dmr_check(void)
{
	char err[300] = "";
	static zone_t z;
	channel_t ch;
	bool ok = go("4 3 8 2 5 0 right ok right 1 2 ok right down down down ok expect:toast=438.250_enregistré",
		     &(ui_app_status_t){ 0 }, err, sizeof err) &&
		  codeplug_zone(0, &z) && z.count > 0 && codeplug_channel(z.channels[z.count - 1], &ch) &&
		  ch.mode == RADIO_MODE_DMR && ch.color_code == 12 && ch.timeslot == 2 && ch.contact == 0 &&
		  ch.rx_hz == 438250000u;
	if (ok) {
		radio_req_zone_pos((uint16_t)(z.count - 1u));
		ok = sim_run("wait:200", err, sizeof err);
		ab_home_from_view(ui_view(), &ui_st, &hm);
		ok = ok && ab_off_mission(ui_view()) && strcmp(hm.a.to, "CC 12 · INT 2") == 0 && hm.a.to_em[0] == 0 &&
		     strcmp(hm.a.big, ch.name) == 0;
		ok = ok && sim_run("pttdown", err, sizeof err) && ab_call_from_view(ui_view(), &ui_st, &cm) &&
		     !cm.arrow && strcmp(cm.to, "CC 12 · INT 2") == 0;
	}
	if (!ok) {
		printf("FAIL nf DMR: '%s' '%s' %s\n", hm.a.big, hm.a.to, err);
		fails++;
	}
}

static void lists_checks(void)
{
	char err[300], buf[400];
	for (size_t i = 0; i < sizeof list_flows / sizeof list_flows[0]; i++) {
		const char *s = list_flows[i];
		sim_reset(sim_geom_find("240x320i10x5"), SIM_MAP_M);
		ab_pref_set(AB_PREF_PTT_SOUND_OFF, 0);
		while (ab_note_count())
			ab_note_delete(0);
		if (strncmp(s, "note3 ", 6) == 0) {
			ab_note_add(446006250, 0, "");
			ab_note_add(446018750, 0, "");
			ab_note_add(446031250, 0, "");
			s += 6;
		}
		// the knob (this key map has none): its step straight to the UI
		snprintf(buf, sizeof buf, "%s", s);
		bool ok = true;
		for (char *t = strtok(buf, " "); ok && t != NULL; t = strtok(NULL, " ")) {
			char one[120];
			snprintf(one, sizeof one, "%s", strcmp(t, "enc+") == 0 ? "wait:150" : t);
			if (strcmp(t, "enc+") == 0) {
				input_event_t ev = { ACT_ENC_STEP, GESTURE_DOWN, 1 };
				ui_app_key(&ev);
			}
			ok = sim_run(one, err, sizeof err);
		}
		if (!ok) {
			printf("FAIL lists '%s': %s\n", list_flows[i], err);
			fails++;
		}
	}
	ab_pref_set(AB_PREF_PTT_SOUND_OFF, 0);
	nf_dmr_check();
	// Emission: the TOT line is always there, "sur 2:00" while none is set (the simulator's)
	sim_reset(sim_geom_find("240x320i10x5"), SIM_MAP_M);
	if (!sim_run("pttdown wait:200", err, sizeof err) || !ab_call_from_view(ui_view(), &ui_st, &cm) ||
	    (ui_view()->tot_s == 0 && strcmp(cm.tot, "sur 2:00") != 0) || cm.tot[0] == '\0') {
		printf("FAIL emission TOT: '%s' %s\n", cm.tot, err);
		fails++;
	}
}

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
		// Discret: BACK does nothing there (the simulator: EXIT held or the Discret side key leave)
		snprintf(path, sizeof path, "%s back", f->path);
		if (strcmp(f->screen, "ab-discret") != 0 && go(path, &st, err, sizeof err) && st.depth >= depth &&
		    strcmp(st.screen, f->screen) == 0) {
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
	home_checks();
	for (size_t i = 0; i < sizeof home_keys / sizeof home_keys[0]; i++)
		if (!side_run(home_keys[i], err, sizeof err)) {
			printf("FAIL home keys '%s': %s\n", home_keys[i], err);
			fails++;
		}
	lists_checks();
	// the quick messages received are ours now
	if (!go("zoneoffer:1234,t ctx left", &st, err, sizeof err) || strcmp(ab_quick_get(0), "AU CONTACT") != 0 ||
	    strcmp(ab_quick_get(2), "MEDIC") != 0) {
		printf("FAIL quick messages received: '%s' %s\n", ab_quick_get(0), err);
		fails++;
	}
	for (uint8_t i = 0; i < AB_QUICK_MAX; i++)
		ab_quick_set(i, "");
	printf("abFlowTest: %zu flows, %d failures\n", sizeof flows / sizeof flows[0], fails);
	return fails != 0;
}
