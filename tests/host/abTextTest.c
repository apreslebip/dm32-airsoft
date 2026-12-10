// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 Après le bip
// The text of Après le bip's screens (core/ui/ab_text.c): our UTF-8 and the radio's one-byte text (the French catalog,
// codeplug names and received messages are Latin-1, with font.h's glyph bytes and text alternates) draw the same
// letters, a letter the fonts lack is drawn without its accent, and the French letters are in every text font.
//     abTextTest [OUT.png]    OUT.png: the screen with "é è à ç ù ô î ’ « »" drawn both ways, to look at
#include <stdio.h>
#include <string.h>
#include "sim/ui_sim.h"
#include "ui/ab_text.h"
#include "ui/gfx.h"

static int checks, fails;

#define CHECK(c) do { checks++; if (!(c)) { fails++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

#define W	200
#define H	48

static color_t shot[2][H][W];

// s drawn in f white on black at the top left, into shot[k]; the pen after it
static int32_t draw(int k, const ab_font_t *f, const char *s)
{
	gfx_fill(0, 0, W, H, 0x0000);
	int32_t end = ab_text(f, AB_PX(2), AB_PX(42), s, 0xFFFF, 0);
	for (int y = 0; y < H; y++)
		for (int x = 0; x < W; x++)
			shot[k][y][x] = gfx_get_pixel(x, y);
	return end;
}

static bool same(const ab_font_t *f, const char *a, const char *b)
{
	int32_t ea = draw(0, f, a), eb = draw(1, f, b);
	return ea == eb && ab_text_width(f, a, 0) == ab_text_width(f, b, 0) && memcmp(shot[0], shot[1], sizeof shot[0]) == 0;
}

static bool inked(const ab_font_t *f, uint16_t cp)
{
	for (int i = 0; i < ab_font_ncp; i++)
		if (ab_font_cps[i] == cp)
			return f->glyphs[i].w > 0 && f->glyphs[i].h > 0;
	return false;
}

static void test_fonts(void)
{
	// every character our French uses, in the three text fonts (the others hold a few signs each)
	static const char *const fr = "àâçéèêëîïôùûüÿœæ·…«»’°–—";
	const ab_font_t *fonts[3] = { &ab_font_r14, &ab_font_b16, &ab_font_b40 };
	for (int i = 0; i < 3; i++)
		for (const char *p = fr; *p;) {
			char one[5] = { 0 };
			int n = ((uint8_t)*p & 0xE0u) == 0xC0u ? 2 : ((uint8_t)*p & 0xF0u) == 0xE0u ? 3 : 1;
			memcpy(one, p, (size_t)n);
			char u8[8];
			ab_text_utf8(one, u8, sizeof u8);
			uint32_t cp = n == 2 ? ((uint32_t)(p[0] & 0x1F) << 6 | (p[1] & 0x3F))
					     : ((uint32_t)(p[0] & 0x0F) << 12 | (uint32_t)(p[1] & 0x3F) << 6 | (p[2] & 0x3F));
			if (!inked(fonts[i], (uint16_t)cp))
				printf("font %d lacks %s\n", i, one);
			CHECK(inked(fonts[i], (uint16_t)cp));
			CHECK(!same(fonts[i], one, "?"));
			p += n;
		}
}

static void test_encodings(void)
{
	const ab_font_t *f = &ab_font_r14;
	// the Latin-1 letters as the UTF-8 ones (a codeplug name, the French catalog)
	CHECK(same(f, "é è à ç ù ô î ’ « »", "\xE9 \xE8 \xE0 \xE7 \xF9 \xF4 \xEE ’ \xAB \xBB"));
	CHECK(same(&ab_font_b16, "Réglages Équipe", "R\xE9glages \xC9" "quipe"));
	CHECK(same(&ab_font_b40, "ÉTÉ", "\xC9" "T\xC9"));
	CHECK(!same(f, "é", "?") && !same(f, "é", "e"));
	// a letter the fonts lack: without its accent, never '?' (capitals too)
	CHECK(same(f, "\xC1\xD1\xD5\xD8\xDD", "ANOOY"));
	CHECK(same(f, "\xE1\xED\xF1\xF3\xFA\xDF", "ainous"));
	CHECK(same(f, "Áñ", "An"));
	// font.h's glyph bytes as their characters
	CHECK(same(f, "\x80\x81\x82\x83\x87\x88", "…·→°↑↓"));
	CHECK(same(f, "\x84\x85\x86", "↑↓←"));
	// text alternates: the first form, the marks drawn as nothing
	CHECK(same(f, "\x1dVerrouill\xE9: maintn *\x1fVerr.\x1e", "Verrouillé: maintn *"));
	CHECK(same(f, "a\x1d" "b\x1f" "c\x1e" "d", "abd"));
	// what is no character at all
	CHECK(same(f, "\x9F", "?"));
	CHECK(same(f, "\xC3", "Ã"));		// a lead byte alone is a Latin-1 letter
}

static void test_utf8(void)
{
	char out[16];
	CHECK(ab_text_utf8("\xE9t\xE9", out, sizeof out) == 5 && strcmp(out, "été") == 0);
	CHECK(ab_text_utf8("déjà", out, sizeof out) == 6 && strcmp(out, "déjà") == 0);
	CHECK(ab_text_utf8("\x1dLong\x1fL\x1e \x81 x", out, sizeof out) == 9 && strcmp(out, "Long · x") == 0);
	CHECK(ab_text_utf8("aé", out, 3) == 1 && strcmp(out, "a") == 0);	// a whole character or none
	// ab_text_fit cuts the radio's text at whole characters too
	gfx_fill(0, 0, W, H, 0x0000);
	ab_text_fit(&ab_font_r14, 0, AB_PX(20), "\xE9\xE9\xE9\xE9\xE9\xE9\xE9\xE9\xE9\xE9", 0xFFFF, 0, AB_PX(40));
}

int main(int argc, char **argv)
{
	sim_reset(sim_geom_find("240x320i10x5"), SIM_MAP_M);
	test_fonts();
	test_encodings();
	test_utf8();
	if (argc > 1) {
		gfx_fill(0, 0, gfx_width(), gfx_height(), 0x0000);
		ab_text(&ab_font_r14, AB_PX(4), AB_PX(20), "UTF-8   é è à ç ù ô î ’ « »", 0xFFFF, 0);
		ab_text(&ab_font_r14, AB_PX(4), AB_PX(40), "Latin-1 \xE9 \xE8 \xE0 \xE7 \xF9 \xF4 \xEE ’ \xAB \xBB", 0xFFFF, 0);
		ab_text(&ab_font_r14, AB_PX(4), AB_PX(60), "Folded  \xC1 \xD1 \xE1 \xF1 \xDF \x81 \x84", 0xFFFF, 0);
		ab_text(&ab_font_b16, AB_PX(4), AB_PX(84), "Réglages \xC9" "quipe", 0xFFFF, 0);
		ab_text(&ab_font_b40, AB_PX(4), AB_PX(130), "été \xE0 \xE7" "a", 0xFFFF, 0);
		CHECK(sim_save_png(argv[1], 2));
	}
	printf("abTextTest: %d checks, %d failures\n", checks, fails);
	return fails != 0;
}
