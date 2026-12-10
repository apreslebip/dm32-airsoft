// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// Where Après le bip's store (ab_store.h) is kept on the radio. The lists (notes, quick messages, FM stations) are key
// families of the codeplug settings area (docs/spec/codeplug-settings.md 3, CODEPLUG_KEY_UI_*): one record per entry,
// kept across power off, firmware updates and codeplug writes that don't carry the area. Each change is one journaled
// sector rewrite, run as a storage job so the UI never waits for the flash. The small prefs are settings
// (settings_t.ui_ext_pref, docs/spec/settings-store.md 3), saved with the rest. Not in the host tests: there the store
// is RAM only (the weak hooks in ab_store.c)
#include "config.h"
#if CONFIG_AB_UI
#include <string.h>
#include "ab_store.h"
#include "codeplug/codeplug_kv.h"
#include "settings/settings.h"
#include "storage/storage.h"
#include "hal_time.h"

static const uint16_t base[AB_LIST_COUNT] = { CODEPLUG_KEY_UI_NOTE, CODEPLUG_KEY_UI_QUICK, CODEPLUG_KEY_UI_STATION };

_Static_assert(AB_PREF_COUNT <= sizeof(((settings_t *)0)->ui_ext_pref), "ab_pref_t outgrew settings_t.ui_ext_pref");

void ab_store_load_hook(void)
{
	uint8_t rec[AB_REC_MAX];
	for (int l = 0; l < AB_LIST_COUNT; l++) {
		codeplug_kv_cursor_t c;
		uint16_t key;
		int n;
		codeplug_kv_begin(&c, base[l], (uint16_t)(base[l] + ab_store_size((ab_list_t)l) - 1u));
		while ((n = codeplug_kv_next(&c, &key, rec, sizeof rec)) >= 0)
			ab_store_take((ab_list_t)l, (uint8_t)(key - base[l]), rec, n < (int)sizeof rec ? n : (int)sizeof rec);
	}
	uint8_t p[sizeof(((settings_t *)0)->ui_ext_pref)];
	for (unsigned i = 0; i < sizeof p; i++)
		p[i] = (uint8_t)settings_read_field(offsetof(settings_t, ui_ext_pref) + i, 1);
	ab_store_take_prefs(p, (uint8_t)sizeof p);
}

// Every entry of every list in one batch: a key per entry, removed past the list's end. The records are copied first,
// so the write sees one generation (a change made meanwhile moves the generation, and ab_store_poll writes again)
static void save_job(void *ctx)
{
	(void)ctx;
	static uint8_t recs[AB_NOTES_MAX + AB_QUICK_MAX + AB_STATIONS_MAX][AB_REC_MAX];
	static codeplug_kv_op_t ops[AB_NOTES_MAX + AB_QUICK_MAX + AB_STATIONS_MAX];
	uint32_t g = ab_store_generation();
	uint8_t n = 0;
	for (int l = 0; l < AB_LIST_COUNT; l++) {
		for (uint8_t i = 0; i < ab_store_size((ab_list_t)l); i++, n++) {
			uint8_t len = ab_store_record((ab_list_t)l, i, recs[n]);
			ops[n].key = (uint16_t)(base[l] + i);
			ops[n].value = recs[n];
			// a quick message absent is the default one; an empty record of another list is no entry
			ops[n].len = len != 0 ? len : CODEPLUG_KV_REMOVE;
		}
	}
	ab_store_saved(g, codeplug_kv_write(ops, n));
}

bool ab_store_save_hook(void)
{
	return storage_job_post(save_job, NULL);
}

uint32_t ab_store_now_s(void)
{
	return hal_millis() / 1000u;
}

void ab_store_pref_hook(ab_pref_t p, uint8_t v)
{
	settings_t *s = settings_begin();
	s->ui_ext_pref[p] = v;
	settings_end(hal_millis());
}
#endif
