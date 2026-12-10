// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// What Après le bip's screens keep (ab_store.h), held in RAM. The lists are read once, at the first use, and written
// after each change through the hooks the radio's side gives (ui_svc_ab_store.c); without them (the host tests) the
// store lives in RAM only. A record's layout is in docs/spec/codeplug-settings.md 3 (keys 0x0B00, 0x0C00, 0x0D00)
#include <string.h>
#include "ab_store.h"

// The quick messages until the user changes them: the simulator's
static const char *const quick_default[AB_QUICK_MAX] = { "EN POSITION", "AU DEPART", "RAS", "RECU" };

static struct {
	bool loaded;
	uint8_t nn, ns;
	ab_note_t note[AB_NOTES_MAX];
	uint32_t station[AB_STATIONS_MAX];
	uint8_t quick_set;			// bit i: message i is the user's, else quick_default[i]
	char quick[AB_QUICK_MAX][AB_QUICK_LEN + 1];
	uint8_t pref[AB_PREF_COUNT];
} st;

// Writes: gen moves at every change of a list; the hook's job reports the generation it kept
static uint32_t gen, saved_gen, failed_gen;
static volatile bool posted;

static void put_u32(uint8_t *p, uint32_t v)
{
	for (int i = 0; i < 4; i++)
		p[i] = (uint8_t)(v >> (8 * i));
}

static uint32_t get_le(const uint8_t *p, int n)
{
	uint32_t v = 0;
	for (int i = 0; i < n && i < 4; i++)
		v |= (uint32_t)p[i] << (8 * i);
	return v;
}

// Loaded records may leave holes (a key missing): close them, and keep the stations in order
static void settle(void)
{
	uint8_t n = 0;
	for (uint8_t i = 0; i < AB_NOTES_MAX; i++)
		if (st.note[i].hz != 0)
			st.note[n++] = st.note[i];
	for (uint8_t i = n; i < AB_NOTES_MAX; i++)
		memset(&st.note[i], 0, sizeof st.note[i]);
	st.nn = n;
	n = 0;
	for (uint8_t i = 0; i < AB_STATIONS_MAX; i++)
		if (st.station[i] != 0)
			st.station[n++] = st.station[i];
	for (uint8_t i = n; i < AB_STATIONS_MAX; i++)
		st.station[i] = 0;
	st.ns = n;
	// a few entries: insertion sort, dropping a frequency stored twice
	for (uint8_t i = 1; i < st.ns; i++) {
		uint32_t v = st.station[i];
		uint8_t j = i;
		while (j > 0 && st.station[j - 1] > v) {
			st.station[j] = st.station[j - 1];
			j--;
		}
		st.station[j] = v;
	}
	n = 0;
	for (uint8_t i = 0; i < st.ns; i++)
		if (n == 0 || st.station[n - 1] != st.station[i])
			st.station[n++] = st.station[i];
	for (uint8_t i = n; i < st.ns; i++)
		st.station[i] = 0;
	st.ns = n;
}

static void ensure(void)
{
	if (st.loaded)
		return;
	memset(&st, 0, sizeof st);
	st.loaded = true;
	ab_store_load_hook();
	settle();
}

static void flush(void)
{
	if (gen == saved_gen || gen == failed_gen || posted)
		return;
	posted = true;
	if (!ab_store_save_hook())
		posted = false;
}

static void changed(void)
{
	gen++;
	flush();
}

// --- Notes ---

bool ab_note_add(uint32_t hz, uint16_t ctcss_dhz, const char *name)
{
	ensure();
	if (hz == 0)
		return false;
	ab_note_t n;
	memset(&n, 0, sizeof n);
	n.hz = hz;
	n.ctcss_dhz = ctcss_dhz;
	n.when_s = ab_store_now_s();
	if (name != NULL)
		strncpy(n.name, name, AB_NOTE_NAME);
	// the same frequency moves first (keeping its name when the new note has none), else the oldest goes when full
	uint8_t from = st.nn < AB_NOTES_MAX ? st.nn : AB_NOTES_MAX - 1u;
	for (uint8_t i = 0; i < st.nn; i++) {
		if (st.note[i].hz == hz) {
			if (n.name[0] == '\0')
				memcpy(n.name, st.note[i].name, sizeof n.name);
			from = i;
			break;
		}
	}
	if (from == st.nn)
		st.nn++;
	memmove(&st.note[1], &st.note[0], from * sizeof st.note[0]);
	st.note[0] = n;
	changed();
	return true;
}

uint8_t ab_note_count(void)
{
	ensure();
	return st.nn;
}

bool ab_note_get(uint8_t i, ab_note_t *out)
{
	ensure();
	if (i >= st.nn || out == NULL)
		return false;
	*out = st.note[i];
	return true;
}

void ab_note_delete(uint8_t i)
{
	ensure();
	if (i >= st.nn)
		return;
	memmove(&st.note[i], &st.note[i + 1], (size_t)(st.nn - i - 1u) * sizeof st.note[0]);
	st.nn--;
	memset(&st.note[st.nn], 0, sizeof st.note[0]);
	changed();
}

// --- Quick messages ---

const char *ab_quick_get(uint8_t i)
{
	ensure();
	if (i >= AB_QUICK_MAX)
		return "";
	return (st.quick_set >> i) & 1u ? st.quick[i] : quick_default[i];
}

// An empty text, or the default one, brings the default back
void ab_quick_set(uint8_t i, const char *text)
{
	ensure();
	if (i >= AB_QUICK_MAX)
		return;
	char t[AB_QUICK_LEN + 1];
	memset(t, 0, sizeof t);
	if (text != NULL)
		strncpy(t, text, AB_QUICK_LEN);
	bool mine = t[0] != '\0' && strcmp(t, quick_default[i]) != 0;
	if (mine == ((st.quick_set >> i) & 1u) && (!mine || strcmp(t, st.quick[i]) == 0))
		return;
	if (mine) {
		memcpy(st.quick[i], t, sizeof t);
		st.quick_set |= (uint8_t)(1u << i);
	} else {
		memset(st.quick[i], 0, sizeof st.quick[i]);
		st.quick_set &= (uint8_t)~(1u << i);
	}
	changed();
}

// --- FM stations ---

uint8_t ab_station_count(void)
{
	ensure();
	return st.ns;
}

uint32_t ab_station_get(uint8_t i)
{
	ensure();
	return i < st.ns ? st.station[i] : 0;
}

bool ab_station_add(uint32_t hz)
{
	ensure();
	if (hz == 0)
		return false;
	uint8_t at = 0;
	while (at < st.ns && st.station[at] < hz)
		at++;
	if (at < st.ns && st.station[at] == hz)
		return true;	// kept once
	if (st.ns >= AB_STATIONS_MAX)
		return false;
	memmove(&st.station[at + 1], &st.station[at], (size_t)(st.ns - at) * sizeof st.station[0]);
	st.station[at] = hz;
	st.ns++;
	changed();
	return true;
}

void ab_station_delete(uint8_t i)
{
	ensure();
	if (i >= st.ns)
		return;
	memmove(&st.station[i], &st.station[i + 1], (size_t)(st.ns - i - 1u) * sizeof st.station[0]);
	st.ns--;
	st.station[st.ns] = 0;
	changed();
}

// --- Prefs ---

uint8_t ab_pref_get(ab_pref_t p)
{
	ensure();
	return p < AB_PREF_COUNT ? st.pref[p] : 0;
}

void ab_pref_set(ab_pref_t p, uint8_t v)
{
	ensure();
	if (p >= AB_PREF_COUNT || st.pref[p] == v)
		return;
	st.pref[p] = v;
	ab_store_pref_hook(p, v);
}

// --- Records, for the hooks ---

uint8_t ab_store_size(ab_list_t l)
{
	return l == AB_LIST_NOTE ? AB_NOTES_MAX : l == AB_LIST_QUICK ? AB_QUICK_MAX : l == AB_LIST_STATION ? AB_STATIONS_MAX : 0;
}

uint8_t ab_store_record(ab_list_t l, uint8_t i, uint8_t *rec)
{
	ensure();
	switch (l) {
	case AB_LIST_NOTE:
		if (i >= st.nn)
			return 0;
		put_u32(rec, st.note[i].hz);
		rec[4] = (uint8_t)st.note[i].ctcss_dhz;
		rec[5] = (uint8_t)(st.note[i].ctcss_dhz >> 8);
		memset(&rec[6], 0, AB_NOTE_NAME);
		memcpy(&rec[6], st.note[i].name, strnlen(st.note[i].name, AB_NOTE_NAME));
		return 6u + AB_NOTE_NAME;
	case AB_LIST_QUICK:
		if (i >= AB_QUICK_MAX || !((st.quick_set >> i) & 1u))
			return 0;
		{
			size_t n = strnlen(st.quick[i], AB_QUICK_LEN);
			memcpy(rec, st.quick[i], n);
			return (uint8_t)n;
		}
	case AB_LIST_STATION:
		if (i >= st.ns)
			return 0;
		put_u32(rec, st.station[i]);
		return 4;
	default:
		return 0;
	}
}

// Called from ab_store_load_hook only (the lists are settled after it)
void ab_store_take(ab_list_t l, uint8_t i, const uint8_t *rec, int n)
{
	switch (l) {
	case AB_LIST_NOTE:
		// a record from a later version may be longer: its first fields are these
		if (i >= AB_NOTES_MAX || n < 6)
			return;
		memset(&st.note[i], 0, sizeof st.note[i]);
		st.note[i].hz = get_le(rec, 4);
		st.note[i].ctcss_dhz = (uint16_t)get_le(&rec[4], 2);
		if (n > 6) {
			int k = n - 6 < AB_NOTE_NAME ? n - 6 : AB_NOTE_NAME;
			memcpy(st.note[i].name, &rec[6], (size_t)k);
			st.note[i].name[k] = '\0';
		}
		st.note[i].when_s = AB_NOTE_EARLIER;
		break;
	case AB_LIST_QUICK:
		if (i >= AB_QUICK_MAX || n < 1 || n > AB_QUICK_LEN || memchr(rec, 0, (size_t)n) != NULL)
			return;
		memset(st.quick[i], 0, sizeof st.quick[i]);
		memcpy(st.quick[i], rec, (size_t)n);
		st.quick_set |= (uint8_t)(1u << i);
		break;
	case AB_LIST_STATION:
		if (i >= AB_STATIONS_MAX || n < 1 || n > 4)
			return;
		st.station[i] = get_le(rec, n);
		break;
	default:
		break;
	}
}

void ab_store_take_prefs(const uint8_t *p, uint8_t n)
{
	memcpy(st.pref, p, n < AB_PREF_COUNT ? n : AB_PREF_COUNT);
}

uint32_t ab_store_generation(void)
{
	return gen;
}

void ab_store_saved(uint32_t g, bool ok)
{
	if (ok)
		saved_gen = g;
	else
		failed_gen = g;
	posted = false;
}

void ab_store_reload(void)
{
	st.loaded = false;
	ensure();
}

void ab_store_poll(void)
{
	ensure();
	flush();
}

// Without the radio's side: RAM only, every change counts as kept, and the clock stands still
__attribute__((weak)) uint32_t ab_store_now_s(void) { return 0; }
__attribute__((weak)) void ab_store_load_hook(void) {}
__attribute__((weak)) bool ab_store_save_hook(void)
{
	ab_store_saved(gen, true);
	return true;
}
__attribute__((weak)) void ab_store_pref_hook(ab_pref_t p, uint8_t v)
{
	(void)p;
	(void)v;
}
