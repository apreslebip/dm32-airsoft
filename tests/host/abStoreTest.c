// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Après le bip's store (core/ui/ab_store.c) in RAM, through its records as the radio keeps them: notes newest first,
// a frequency noted again moved first, the oldest dropped when full, delete; the quick messages' defaults and changes;
// the stations in order and once; the prefs; a write held back retried; records taken back at the next start
#include <stdio.h>
#include <string.h>
#include "ab_store.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

// The radio's side, simulated: records kept per list, a write that can be refused, a clock
static uint8_t kept[AB_LIST_COUNT][AB_NOTES_MAX][AB_REC_MAX];
static uint8_t kept_n[AB_LIST_COUNT][AB_NOTES_MAX];
static uint8_t kept_pref[AB_PREF_COUNT];
static bool refuse, loading_done;
static int saves, pref_writes;
static uint32_t clock_s;

uint32_t ab_store_now_s(void) { return clock_s; }

void ab_store_load_hook(void)
{
	for (int l = 0; l < AB_LIST_COUNT; l++)
		for (uint8_t i = 0; i < ab_store_size((ab_list_t)l); i++)
			if (kept_n[l][i])
				ab_store_take((ab_list_t)l, i, kept[l][i], kept_n[l][i]);
	ab_store_take_prefs(kept_pref, AB_PREF_COUNT);
	loading_done = true;
}

bool ab_store_save_hook(void)
{
	if (refuse)
		return false;
	saves++;
	for (int l = 0; l < AB_LIST_COUNT; l++)
		for (uint8_t i = 0; i < ab_store_size((ab_list_t)l); i++)
			kept_n[l][i] = ab_store_record((ab_list_t)l, i, kept[l][i]);
	ab_store_saved(ab_store_generation(), true);
	return true;
}

void ab_store_pref_hook(ab_pref_t p, uint8_t v)
{
	kept_pref[p] = v;
	pref_writes++;
}

static uint32_t note_hz(uint8_t i)
{
	ab_note_t n;
	return ab_note_get(i, &n) ? n.hz : 0;
}

static void test_notes(void)
{
	CHECK(ab_note_count() == 0);
	CHECK(loading_done);
	CHECK(!ab_note_add(0, 0, ""));
	clock_s = 100;
	CHECK(ab_note_add(446006250u, 885, ""));
	clock_s = 200;
	CHECK(ab_note_add(446018750u, 0, "HAUTE"));
	CHECK(ab_note_count() == 2 && note_hz(0) == 446018750u && note_hz(1) == 446006250u);
	ab_note_t n;
	CHECK(ab_note_get(1, &n) && n.ctcss_dhz == 885 && n.when_s == 100 && n.name[0] == 0);
	CHECK(ab_note_get(0, &n) && strcmp(n.name, "HAUTE") == 0);
	CHECK(!ab_note_get(2, &n));
	// noted again: moved first, not doubled, its name kept when the new note has none
	clock_s = 300;
	CHECK(ab_note_add(446018750u, 670, ""));
	CHECK(ab_note_count() == 2 && note_hz(0) == 446018750u);
	CHECK(ab_note_get(0, &n) && n.ctcss_dhz == 670 && strcmp(n.name, "HAUTE") == 0 && n.when_s == 300);
	// a name too long is cut
	CHECK(ab_note_add(430000000u, 0, "ABCDEFGHIJKLMNOP"));
	CHECK(ab_note_get(0, &n) && strcmp(n.name, "ABCDEFGHIJKL") == 0);
	ab_note_delete(0);
	// full: the oldest goes
	for (uint32_t k = 0; k < AB_NOTES_MAX; k++)
		CHECK(ab_note_add(440000000u + k * 12500u, 0, ""));
	CHECK(ab_note_count() == AB_NOTES_MAX);
	CHECK(note_hz(0) == 440000000u + (AB_NOTES_MAX - 1) * 12500u && note_hz(AB_NOTES_MAX - 1) == 440000000u);
	CHECK(ab_note_add(445000000u, 0, ""));
	CHECK(ab_note_count() == AB_NOTES_MAX && note_hz(0) == 445000000u && note_hz(AB_NOTES_MAX - 1) == 440012500u);
	// the same frequency moved from the end of a full list drops nothing
	CHECK(ab_note_add(440012500u, 0, ""));
	CHECK(ab_note_count() == AB_NOTES_MAX && note_hz(0) == 440012500u && note_hz(1) == 445000000u &&
	      note_hz(AB_NOTES_MAX - 1) == 440025000u);
	// delete
	ab_note_delete(1);
	CHECK(ab_note_count() == AB_NOTES_MAX - 1 && note_hz(1) == 440000000u + (AB_NOTES_MAX - 1) * 12500u);
	ab_note_delete(AB_NOTES_MAX);	// past the end: nothing
	CHECK(ab_note_count() == AB_NOTES_MAX - 1);
	while (ab_note_count())
		ab_note_delete(0);
	CHECK(note_hz(0) == 0);
}

static void test_quick(void)
{
	CHECK(strcmp(ab_quick_get(0), "EN POSITION") == 0 && strcmp(ab_quick_get(3), "RECU") == 0);
	CHECK(strcmp(ab_quick_get(AB_QUICK_MAX), "") == 0);
	int s = saves;
	ab_quick_set(1, "AU DEPART");	// the default: no change
	CHECK(saves == s);
	ab_quick_set(1, "CONTACT EST");
	CHECK(saves == s + 1 && strcmp(ab_quick_get(1), "CONTACT EST") == 0);
	ab_quick_set(1, "CONTACT EST");
	CHECK(saves == s + 1);
	ab_quick_set(2, "UN TEXTE BIEN TROP LONG");
	CHECK(strlen(ab_quick_get(2)) == AB_QUICK_LEN);
	ab_quick_set(2, "");	// back to the default
	CHECK(strcmp(ab_quick_get(2), "RAS") == 0);
}

static void test_stations(void)
{
	CHECK(ab_station_add(98200000u) && ab_station_add(87600000u) && ab_station_add(105500000u));
	CHECK(ab_station_add(98200000u));	// kept once
	CHECK(ab_station_count() == 3 && ab_station_get(0) == 87600000u && ab_station_get(1) == 98200000u &&
	      ab_station_get(2) == 105500000u && ab_station_get(3) == 0);
	for (uint32_t k = 0; ab_station_count() < AB_STATIONS_MAX; k++)
		CHECK(ab_station_add(88000000u + k * 1000000u));
	CHECK(!ab_station_add(107900000u));
	for (uint8_t i = 1; i < ab_station_count(); i++)
		CHECK(ab_station_get(i - 1) < ab_station_get(i));
	ab_station_delete(0);
	CHECK(ab_station_count() == AB_STATIONS_MAX - 1 && ab_station_get(0) == 88000000u);
}

static void test_prefs(void)
{
	CHECK(ab_pref_get(AB_PREF_THEME) == 0 && ab_pref_get(AB_PREF_COUNT) == 0);
	ab_pref_set(AB_PREF_SK1, 3);
	ab_pref_set(AB_PREF_SK1, 3);	// same value: not written again
	CHECK(ab_pref_get(AB_PREF_SK1) == 3 && pref_writes == 1 && kept_pref[AB_PREF_SK1] == 3);
	ab_pref_set(AB_PREF_COUNT, 1);
	CHECK(pref_writes == 1);
}

// A write refused (another flash write going on) is tried again by ab_store_poll
static void test_retry(void)
{
	refuse = true;
	int s = saves;
	CHECK(ab_note_add(446100000u, 0, ""));
	CHECK(saves == s && kept_n[AB_LIST_NOTE][0] == 0);
	refuse = false;
	ab_store_poll();
	CHECK(saves == s + 1 && kept_n[AB_LIST_NOTE][0] == 18);
	ab_store_poll();	// nothing changed since: no write
	CHECK(saves == s + 1);
}

// The records as kept, read back: what a restart finds (notes from before have no age)
static void test_records(void)
{
	uint8_t rec[AB_REC_MAX];
	CHECK(ab_note_add(446093750u, 885, "SIERRA"));
	CHECK(ab_store_record(AB_LIST_NOTE, 0, rec) == 18);
	CHECK(rec[0] == 0xB6 && rec[1] == 0xD9 && rec[2] == 0x96 && rec[3] == 0x1A);	// 446093750 = 0x1A96D9B6
	CHECK(rec[4] == 0x75 && rec[5] == 0x03 && memcmp(&rec[6], "SIERRA\0\0\0\0\0\0", 12) == 0);
	CHECK(ab_store_record(AB_LIST_NOTE, AB_NOTES_MAX - 1, rec) == 0);
	CHECK(ab_store_record(AB_LIST_QUICK, 0, rec) == 0);	// a default: no record
	CHECK(ab_store_record(AB_LIST_QUICK, 1, rec) == 11 && memcmp(rec, "CONTACT EST", 11) == 0);
	CHECK(ab_store_record(AB_LIST_STATION, 0, rec) == 4);
	CHECK(ab_store_size(AB_LIST_NOTE) == AB_NOTES_MAX && ab_store_size(AB_LIST_STATION) == AB_STATIONS_MAX);

	// a restart: everything comes back from the records; the notes' age is unknown
	uint8_t nn = ab_note_count(), ns = ab_station_count();
	loading_done = false;
	ab_store_reload();
	CHECK(loading_done);
	ab_note_t n;
	CHECK(ab_note_count() == nn && ab_note_get(0, &n) && n.hz == 446093750u && n.ctcss_dhz == 885 &&
	      strcmp(n.name, "SIERRA") == 0 && n.when_s == AB_NOTE_EARLIER);
	CHECK(note_hz(1) == 446100000u);
	CHECK(strcmp(ab_quick_get(1), "CONTACT EST") == 0 && strcmp(ab_quick_get(0), "EN POSITION") == 0);
	CHECK(ab_station_count() == ns && ab_station_get(0) == 88000000u);
	CHECK(ab_pref_get(AB_PREF_SK1) == 3);

	// records with holes, out of order, or that can't be taken: the lists close up and keep their order
	memset(kept_n, 0, sizeof kept_n);
	kept_n[AB_LIST_NOTE][3] = 6;
	memcpy(kept[AB_LIST_NOTE][3], "\x10\x27\x00\x00\x00\x00", 6);	// 10000 Hz, short record: no name
	kept_n[AB_LIST_NOTE][5] = 4;	// too short: left
	kept_n[AB_LIST_STATION][2] = 4;
	memcpy(kept[AB_LIST_STATION][2], "\xc0\x69\xda\x05", 4);	// 98200000
	kept_n[AB_LIST_STATION][6] = 4;
	memcpy(kept[AB_LIST_STATION][6], "\x80\xab\x38\x05", 4);	// 87600000
	kept_n[AB_LIST_QUICK][0] = 2;
	memcpy(kept[AB_LIST_QUICK][0], "A\0", 2);	// a 0 inside: left, the default stays
	ab_store_reload();
	CHECK(ab_note_count() == 1 && note_hz(0) == 10000u && ab_note_get(0, &n) && n.name[0] == 0);
	CHECK(ab_station_count() == 2 && ab_station_get(0) == 87600000u && ab_station_get(1) == 98200000u);
	CHECK(strcmp(ab_quick_get(0), "EN POSITION") == 0);
}

int main(void)
{
	test_notes();
	test_quick();
	test_stations();
	test_prefs();
	test_retry();
	test_records();
	printf("abStoreTest: %d failures\n", failures);
	return failures != 0;
}
