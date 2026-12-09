// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Draws one scene of tests/host/ab_scene_*.c on the DM-32UV's frame buffer (256 colors, the safe area 220 x 310) and
// writes it as a binary PPM, to be compared with the web simulator's screenshot of the same scene
// (tools/apreslebip_check.py, which also writes the scene table this is linked with)
//     abHomeRender SCENE OUT.ppm
#include <stdio.h>
#include <string.h>
#include "gfx.h"

typedef struct {
	const char *name;
	void (*draw)(void);
} ab_scene_t;
extern const ab_scene_t ab_scenes[];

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

int main(int argc, char **argv)
{
	const ab_scene_t *sc = NULL;
	for (int i = 0; argc == 3 && ab_scenes[i].name != NULL; i++)
		if (strcmp(ab_scenes[i].name, argv[1]) == 0)
			sc = &ab_scenes[i];
	if (sc == NULL) {
		fprintf(stderr, "usage: abHomeRender SCENE OUT.ppm (a scene of tests/host/ab_scene_*.c)\n");
		return 2;
	}
	if (!gfx_init(&disp)) {
		fprintf(stderr, "gfx_init failed\n");
		return 1;
	}
	sc->draw();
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
