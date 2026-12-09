// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Draws Home (core/ui/ab_home.c) for a fixed scene on the DM-32UV's frame buffer (256 colors, the safe area 220 x
// 310) and writes it as a binary PPM, to be compared with the web simulator's screenshot of the same scene
// (tools/apreslebip_compare.py).
//     abHomeRender SCENE OUT.ppm      SCENE: home (the simulator's start: A on GOLF, B on HAUTE, the team), tx (5 s
//                                     transmitting on A), rx (Paul talking to Golf for 3 s)
#include <stdio.h>
#include <string.h>
#include "ab_call.h"
#include "ab_tiles.h"
#include "ab_home.h"
#include "gfx.h"

static void d_init(void) {}
static void d_flush(const void *fb, const uint16_t *pal, uint16_t y0, uint16_t y1)
{
	(void)fb;
	(void)pal;
	(void)y0;
	(void)y1;
}
static void d_insets(uint16_t c) { (void)c; }
static hal_display_t disp = { .width = 240, .height = 320, .bpp = 8, .inset_left = 10, .inset_right = 10,
			      .inset_top = 5, .inset_bottom = 5, .fb_safe_area = true, .fill_insets = d_insets,
			      .init = d_init, .flush_indexed = d_flush };

static void set(char *d, const char *s) { strcpy(d, s); }

static void scene_home(ab_home_t *m)
{
	memset(m, 0, sizeof *m);
	m->a.kind = AB_CARD_A;
	m->a.expanded = true;
	set(m->a.list, "TACFOR RDS");
	set(m->a.state, "PTT");
	set(m->a.big, "GOLF");
	set(m->a.to_em, "Groupe");
	set(m->a.to, " · 8 radios");
	set(m->a.freq, "438.250");
	set(m->a.freq_sub, "00");
	set(m->a.tag2, "POWER MID");
	m->has_b = true;
	m->b.kind = AB_CARD_B;
	set(m->b.list, "TACFOR RDS");
	set(m->b.state, "écoute");
	set(m->b.line, "HAUTE · 446.006");
	set(m->b.freq_sub, "25");
	m->has_team = true;
	set(m->team_note, "3 plus proches");
	m->team_n = 3;
	set(m->team[0].name, "Ines");
	set(m->team[0].where, "80 m O");
	set(m->team[1].name, "Paul");
	set(m->team[1].where, "120 m NE");
	set(m->team[2].name, "Marc");
	set(m->team[2].where, "310 m S");
	set(m->bar_left_key, "P1");
	set(m->bar_left, "Réglages");
	m->bar_left_card = 'A';
	set(m->bar_right_key, "P2");
	set(m->bar_right, "Menu");
}

static void scene_tx(ab_call_t *c)
{
	memset(c, 0, sizeof *c);
	c->seconds = 5;
	c->card = 'A';
	set(c->list, "TACFOR RDS");
	set(c->big, "GOLF");
	c->arrow = true;
	set(c->to_em, "Groupe");
	set(c->to, " · 8 radios");
	set(c->tag1, "438.250");
	set(c->tag1_sub, "00");
	set(c->tag2, "POWER MID");
	set(c->meter, "Micro");
	set(c->tot, "sur 2:00");
	set(c->key1, "PTT");
	set(c->act1, "Relâcher pour arrêter");
}

static void scene_rx(ab_call_t *c)
{
	memset(c, 0, sizeof *c);
	c->rx = true;
	c->seconds = 3;
	c->card = 'A';
	set(c->list, "TACFOR RDS");
	set(c->big, "PAUL");
	c->arrow = true;
	set(c->tag_role, "CHEF");
	set(c->tag1, "120 m NE");
	c->tags_first = true;
	set(c->to_em, "parle à");
	set(c->to, " Golf");
	set(c->meter, "Signal");
	c->lit = 7;
	set(c->key1, "PTT");
	set(c->act1, "Répondre");
	set(c->key2, "SK1");
	set(c->act2, "Paul seul");
}

// rx with a name longer than the line: cut with an ellipsis
static void scene_rx_long(ab_call_t *c)
{
	scene_rx(c);
	set(c->big, "Q1ABC JOE");
	set(c->act2, "Q1ABC Joe seul");
}

static void tile(ab_tiles_t *m, const char *l, const char *v, const char *sub)
{
	ab_tile_t *t = &m->t[m->n++];
	set(t->label, l);
	set(t->value, v);
	set(t->vsub, sub);
}

// P1 on Home: A's settings, the power tile selected
static void scene_tiles(ab_tiles_t *m)
{
	memset(m, 0, sizeof *m);
	m->card = 'A';
	set(m->head, "TACFOR RDS · DMR");
	set(m->name, "GOLF");
	set(m->freq, "438.250");
	set(m->freq_sub, "00");
	tile(m, "Canal", "CH 01", "");
	tile(m, "Puiss.", "Moyenne", "");
	tile(m, "A qui", "Golf", "");
	tile(m, "Interv.", "2", "");
	tile(m, "Couleur", "CC 1", "");
	tile(m, "Nom", "GOLF", "");
	tile(m, "Fréq.", "438.250", "00");
	tile(m, "Mode", "DMR", "");
	tile(m, "Son PTT", "Oui", "");
	m->sel = 1;
	set(m->hint, "Puissance d'emission");
}

int main(int argc, char **argv)
{
	if (argc != 3 || (strcmp(argv[1], "home") != 0 && strcmp(argv[1], "tx") != 0 && strcmp(argv[1], "rx") != 0 &&
			  strcmp(argv[1], "rx_long") != 0 && strcmp(argv[1], "tiles") != 0)) {
		fprintf(stderr, "usage: abHomeRender home|tx|rx|rx_long|tiles OUT.ppm\n");
		return 2;
	}
	if (!gfx_init(&disp)) {
		fprintf(stderr, "gfx_init failed\n");
		return 1;
	}
	if (strcmp(argv[1], "home") == 0) {
		ab_home_t m;
		scene_home(&m);
		ab_home_draw(&m);
	} else if (strcmp(argv[1], "tiles") == 0) {
		static ab_tiles_t m;
		scene_tiles(&m);
		ab_tiles_draw(&m);
	} else {
		ab_call_t c;
		if (strcmp(argv[1], "tx") == 0)
			scene_tx(&c);
		else if (strcmp(argv[1], "rx_long") == 0)
			scene_rx_long(&c);
		else
			scene_rx(&c);
		ab_call_draw(&c);
	}
	FILE *f = fopen(argv[2], "wb");
	if (f == NULL)
		return 1;
	int w = gfx_width(), h = gfx_height();
	fprintf(f, "P6\n%d %d\n255\n", w, h);
	for (int y = 0; y < h; y++)
		for (int x = 0; x < w; x++) {
			color_t c = gfx_get_pixel(x, y);
			unsigned char rgb[3] = { (unsigned char)((c >> 11) * 255 / 31), (unsigned char)(((c >> 5) & 63) * 255 / 63),
						 (unsigned char)((c & 31) * 255 / 31) };
			fwrite(rgb, 1, 3, f);
		}
	fclose(f);
	return 0;
}
