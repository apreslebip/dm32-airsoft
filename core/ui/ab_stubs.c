// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Every screen of the simulator not yet ported: a weak stand-in each (its title, "Pas encore", Back), replaced by the
// strong definition in core/ui/ab_<name>_screen.c once the screen is ported
#include "ab_ds.h"
#include "ui_nav.h"

static void stub(const char *title)
{
	gfx_clear(AB_BG);
	ab_title(title);
	ab_text(&ab_font_r14, AB_PX(6), ab_baseline(&ab_font_r14, AB_PX(40), 2150), "Pas encore sur la radio", AB_SUB, 0);
	ab_bar_item_t it[1] = { { "⌂", "Retour", 0, true } };
	ab_bar(it, 1);
}

static void d_listes(void) { stub("LISTES"); }
__attribute__((weak)) const ui_scr_def_t ab_listes_screen = { .name = "ab-listes", .flags = SF_FIELD, .draw = d_listes };
static void d_notes(void) { stub("NOTES"); }
__attribute__((weak)) const ui_scr_def_t ab_notes_screen = { .name = "ab-notes", .flags = SF_FIELD, .draw = d_notes };
static void d_picker(void) { stub("PICKER"); }
__attribute__((weak)) const ui_scr_def_t ab_picker_screen = { .name = "ab-picker", .flags = SF_FIELD, .draw = d_picker };
static void d_bpick(void) { stub("BPICK"); }
__attribute__((weak)) const ui_scr_def_t ab_bpick_screen = { .name = "ab-bpick", .flags = SF_FIELD, .draw = d_bpick };
static void d_sousa(void) { stub("SOUSA"); }
__attribute__((weak)) const ui_scr_def_t ab_sousa_screen = { .name = "ab-sousa", .flags = SF_FIELD, .draw = d_sousa };
static void d_scanlist(void) { stub("SCANLIST"); }
__attribute__((weak)) const ui_scr_def_t ab_scanlist_screen = { .name = "ab-scanlist", .flags = SF_FIELD, .draw = d_scanlist };
static void d_nom(void) { stub("NOM"); }
__attribute__((weak)) const ui_scr_def_t ab_nom_screen = { .name = "ab-nom", .flags = SF_FIELD, .draw = d_nom };
static void d_aqui(void) { stub("AQUI"); }
__attribute__((weak)) const ui_scr_def_t ab_aqui_screen = { .name = "ab-aqui", .flags = SF_FIELD, .draw = d_aqui };
static void d_texte(void) { stub("TEXTE"); }
__attribute__((weak)) const ui_scr_def_t ab_texte_screen = { .name = "ab-texte", .flags = SF_FIELD, .draw = d_texte };
static void d_relire(void) { stub("RELIRE"); }
__attribute__((weak)) const ui_scr_def_t ab_relire_screen = { .name = "ab-relire", .flags = SF_FIELD, .draw = d_relire };
static void d_ecrire(void) { stub("ECRIRE"); }
__attribute__((weak)) const ui_scr_def_t ab_ecrire_screen = { .name = "ab-ecrire", .flags = SF_FIELD, .draw = d_ecrire };
static void d_msgs(void) { stub("MSGS"); }
__attribute__((weak)) const ui_scr_def_t ab_msgs_screen = { .name = "ab-msgs", .flags = SF_FIELD, .draw = d_msgs };
static void d_discret(void) { stub("DISCRET"); }
__attribute__((weak)) const ui_scr_def_t ab_discret_screen = { .name = "ab-discret", .flags = SF_FIELD, .draw = d_discret };
static void d_reglages(void) { stub("REGLAGES"); }
__attribute__((weak)) const ui_scr_def_t ab_reglages_screen = { .name = "ab-reglages", .flags = SF_FIELD, .draw = d_reglages };
static void d_squelch(void) { stub("SQUELCH"); }
__attribute__((weak)) const ui_scr_def_t ab_squelch_screen = { .name = "ab-squelch", .flags = SF_FIELD, .draw = d_squelch };
static void d_energie(void) { stub("ENERGIE"); }
__attribute__((weak)) const ui_scr_def_t ab_energie_screen = { .name = "ab-energie", .flags = SF_FIELD, .draw = d_energie };
static void d_info(void) { stub("INFO"); }
__attribute__((weak)) const ui_scr_def_t ab_info_screen = { .name = "ab-info", .flags = SF_FIELD, .draw = d_info };
static void d_affichage(void) { stub("AFFICHAGE"); }
__attribute__((weak)) const ui_scr_def_t ab_affichage_screen = { .name = "ab-affichage", .flags = SF_FIELD, .draw = d_affichage };
static void d_touches(void) { stub("TOUCHES"); }
__attribute__((weak)) const ui_scr_def_t ab_touches_screen = { .name = "ab-touches", .flags = SF_FIELD, .draw = d_touches };
static void d_langue(void) { stub("LANGUE"); }
__attribute__((weak)) const ui_scr_def_t ab_langue_screen = { .name = "ab-langue", .flags = SF_FIELD, .draw = d_langue };
static void d_discretc(void) { stub("DISCRETC"); }
__attribute__((weak)) const ui_scr_def_t ab_discretc_screen = { .name = "ab-discretc", .flags = SF_FIELD, .draw = d_discretc };
static void d_equipe(void) { stub("EQUIPE"); }
__attribute__((weak)) const ui_scr_def_t ab_equipe_screen = { .name = "ab-equipe", .flags = SF_FIELD, .draw = d_equipe };
static void d_fiche(void) { stub("FICHE"); }
__attribute__((weak)) const ui_scr_def_t ab_fiche_screen = { .name = "ab-fiche", .flags = SF_FIELD, .draw = d_fiche };
static void d_scope(void) { stub("SCOPE"); }
__attribute__((weak)) const ui_scr_def_t ab_scope_screen = { .name = "ab-scope", .flags = SF_FIELD, .draw = d_scope };
static void d_copy(void) { stub("COPY"); }
__attribute__((weak)) const ui_scr_def_t ab_copy_screen = { .name = "ab-copy", .flags = SF_FIELD, .draw = d_copy };
static void d_partage(void) { stub("PARTAGE"); }
__attribute__((weak)) const ui_scr_def_t ab_partage_screen = { .name = "ab-partage", .flags = SF_FIELD, .draw = d_partage };
static void d_partage2(void) { stub("PARTAGE2"); }
__attribute__((weak)) const ui_scr_def_t ab_partage2_screen = { .name = "ab-partage2", .flags = SF_FIELD, .draw = d_partage2 };
static void d_partage3(void) { stub("PARTAGE3"); }
__attribute__((weak)) const ui_scr_def_t ab_partage3_screen = { .name = "ab-partage3", .flags = SF_FIELD, .draw = d_partage3 };
static void d_envoi(void) { stub("ENVOI"); }
__attribute__((weak)) const ui_scr_def_t ab_envoi_screen = { .name = "ab-envoi", .flags = SF_FIELD, .draw = d_envoi };
static void d_fm(void) { stub("FM"); }
__attribute__((weak)) const ui_scr_def_t ab_fm_screen = { .name = "ab-fm", .flags = SF_FIELD, .draw = d_fm };
static void d_nf(void) { stub("NF"); }
__attribute__((weak)) const ui_scr_def_t ab_nf_screen = { .name = "ab-nf", .flags = SF_FIELD, .draw = d_nf };

// The hooks of ab_hooks.h, until a module defines them
#include "ab_hooks.h"
__attribute__((weak)) void ab_view_tick(const radio_view_t *v, uint32_t now_ms) { (void)v; (void)now_ms; }
__attribute__((weak)) bool ab_ptt_wanted(void) { return false; }
__attribute__((weak)) bool ab_key_first(const input_event_t *ev) { (void)ev; return false; }
__attribute__((weak)) void ab_home_reached(void) {}

// The store of ab_store.h, until ab_store.c keeps it
#include "ab_store.h"
__attribute__((weak)) bool ab_note_add(uint32_t hz, uint16_t ctcss_dhz, const char *name)
{
	(void)hz; (void)ctcss_dhz; (void)name;
	return false;
}
__attribute__((weak)) uint8_t ab_note_count(void) { return 0; }
__attribute__((weak)) bool ab_note_get(uint8_t i, ab_note_t *out) { (void)i; (void)out; return false; }
__attribute__((weak)) void ab_note_delete(uint8_t i) { (void)i; }
__attribute__((weak)) const char *ab_quick_get(uint8_t i) { (void)i; return ""; }
__attribute__((weak)) void ab_quick_set(uint8_t i, const char *text) { (void)i; (void)text; }
__attribute__((weak)) uint8_t ab_station_count(void) { return 0; }
__attribute__((weak)) uint32_t ab_station_get(uint8_t i) { (void)i; return 0; }
__attribute__((weak)) bool ab_station_add(uint32_t hz) { (void)hz; return false; }
__attribute__((weak)) void ab_station_delete(uint8_t i) { (void)i; }
__attribute__((weak)) uint8_t ab_pref_get(ab_pref_t p) { (void)p; return 0; }
__attribute__((weak)) void ab_pref_set(ab_pref_t p, uint8_t v) { (void)p; (void)v; }
