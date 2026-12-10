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
		snprintf(path, sizeof path, "%s back", f->path);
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
	printf("abFlowTest: %zu flows, %d failures\n", sizeof flows / sizeof flows[0], fails);
	return fails != 0;
}
