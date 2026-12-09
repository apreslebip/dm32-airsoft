// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The design system's components (ab_ds.h), laid out as the simulator's CSS lays them out
#include <string.h>
#include "ab_ds.h"

#define P(n)		AB_PX(n)
#define LH14		2150
#define LH16		2457		// line-height 1.2 at 16 px (19.1953125)

// a % of fg over bg, per 8-bit channel
static color_t mixp(color_t fg, color_t bg, unsigned pct)
{
	unsigned fr = (fg >> 11) * 255u / 31u, fgg = ((fg >> 5) & 63u) * 255u / 63u, fb = (fg & 31u) * 255u / 31u;
	unsigned br = (bg >> 11) * 255u / 31u, bgg = ((bg >> 5) & 63u) * 255u / 63u, bb = (bg & 31u) * 255u / 31u;
	return RGB565((fr * pct + br * (100u - pct) + 50u) / 100u, (fgg * pct + bgg * (100u - pct) + 50u) / 100u,
		      (fb * pct + bb * (100u - pct) + 50u) / 100u);
}

static color_t ctx_color(ab_ctx_t c)
{
	return c == AB_CTX_B ? AB_AMBER : c == AB_CTX_SCAN ? AB_VIOLET : c == AB_CTX_APPS ? AB_GREEN : AB_BLUE;
}

color_t ab_sel_fill(ab_ctx_t c)
{
	static const uint8_t pct[] = { 7, 8, 11, 7 };	// --fa --fb --fs --fg
	return mixp(ctx_color(c), AB_BG, pct[c]);
}

color_t ab_sel_frame(ab_ctx_t c)
{
	static const uint8_t pct[] = { 97, 69, 89, 87 };	// --ba --bb --bs --bgr, over the fill
	return mixp(ctx_color(c), ab_sel_fill(c), pct[c]);
}

void ab_title(const char *title)
{
	const ab_font_t *f = &ab_font_r14;
	ab_box(0, 0, P(220), P(24), 3, 0, AB_BG, mixp(AB_TX, AB_BG, 7), true);
	ab_text(f, P(6), ab_baseline(f, ab_center(P(24) - LH14), LH14), title, AB_SUB, 0);
}

void ab_toast(const char *title, const char *line, ab_ctx_t ctx, bool refused)
{
	// .tov: rgba(0, 0, 0, .55) over the whole screen
	for (int y = 0; y < 310; y++)
		for (int x = 0; x < 220; x++) {
			color_t c = gfx_get_pixel(x, y);
			unsigned r = (c >> 11) * 255u / 31u, g = ((c >> 5) & 63u) * 255u / 63u, b = (c & 31u) * 255u / 31u;
			gfx_pixel(x, y, RGB565(r * 45u / 100u, g * 45u / 100u, b * 45u / 100u));
		}
	// .hud: 140 px wide, at least 120 high, padding 12px 8px, its lines 5 px apart and centered
	const ab_font_t *fi = &ab_font_b40, *fb = &ab_font_b16, *f = &ab_font_r14;
	// the title wraps at spaces to fit 124 px (140 less the padding), up to three lines 18.4 px apart (.hud b)
	char tl[3][40];
	int nt = 0;
	const char *p = title;
	while (*p && nt < 3) {
		size_t best = 0, i = 0;
		char buf[40];
		while (p[i] && i < sizeof buf - 1) {
			if (p[i] == ' ' || p[i + 1] == '\0') {
				size_t k = p[i] == ' ' ? i : i + 1;
				memcpy(buf, p, k);
				buf[k] = '\0';
				if (best != 0 && ab_text_width(fb, buf, 0) > P(124))
					break;
				best = k;
			}
			i++;
		}
		if (best == 0)
			best = i;
		if (nt == 2)
			best = strlen(p) < sizeof tl[0] ? strlen(p) : sizeof tl[0] - 1;
		memcpy(tl[nt], p, best);
		tl[nt++][best] = '\0';
		p += best;
		while (*p == ' ')
			p++;
	}
	if (nt == 0)
		tl[nt++][0] = '\0';
	int32_t lh16 = P(18) + P(2) / 5;	// 18.4 px
	int32_t ih = P(40), th = LH16 + (nt - 1) * lh16, lh = line[0] ? LH14 : 0;
	int32_t ch = ih + P(5) + th + (line[0] ? P(5) + lh : 0);
	int32_t h = ch + P(24) < P(120) ? P(120) : ch + P(24);
	int32_t x = P(40), y = ab_center(P(310) - h) * 2 / 2;
	ab_box(x, y, P(140), h, 4, 0, AB_BG, mixp(AB_TX, AB_BG, 10), true);
	int32_t top = y + ab_center(h - ch);
	const char *icon = refused ? "✕" : "✓";
	ab_text(fi, x + ab_center(P(140) - ab_text_width(fi, icon, 0)), ab_baseline(fi, top, ih), icon,
		refused ? AB_RED : ctx_color(ctx), 0);
	top += ih + P(5);
	for (int i = 0; i < nt; i++) {
		int32_t ly = top + i * lh16;
		ab_text_fit(fb, x + ab_center(P(140) - ab_text_width(fb, tl[i], 0)), ab_baseline(fb, ly, LH16), tl[i], AB_TX, 0,
			x + P(132));
	}
	if (line[0]) {
		top += th + P(5);
		ab_text(f, x + ab_center(P(140) - ab_text_width(f, line, 0)), ab_baseline(f, top, lh), line, AB_SUB, 0);
	}
}

void ab_toast_text(const char *text, ab_ctx_t ctx)
{
	// as the simulator's TOASTH: "Title · line" or "Title : line"; a refusal (its first words) is red with a cross
	static const char *const refusals[] = { "Pas de", "Hors bande", "Verrouillé", "Rien sous A", "A est en FM",
						"Message vide", "Cocher une liste", "Molette : canal FM", "Pas encore" };
	bool refused = false;
	for (size_t i = 0; i < sizeof refusals / sizeof refusals[0]; i++)
		if (strncmp(text, refusals[i], strlen(refusals[i])) == 0)
			refused = true;
	char title[40], line[40];
	const char *cut = strstr(text, " · "), *cut2 = strstr(text, " : ");
	size_t skip = 4;		// " · " is 4 bytes (the dot is two), " : " three
	if (cut == NULL || (cut2 != NULL && cut2 < cut)) {
		cut = cut2;
		skip = 3;
	}
	size_t n = cut != NULL ? (size_t)(cut - text) : strlen(text);
	if (n >= sizeof title)
		n = sizeof title - 1;
	memcpy(title, text, n);
	title[n] = '\0';
	line[0] = '\0';
	if (cut != NULL) {
		strncpy(line, cut + skip, sizeof line - 1);
		line[sizeof line - 1] = '\0';
	}
	ab_toast(title, line, ctx, refused);
}

void ab_sub(int32_t y, const char *left, char card, const char *right)
{
	const ab_font_t *f = &ab_font_r14;
	ab_fill(0, y + P(21), P(220), P(1), AB_LN);
	int32_t top = y + ab_center(P(21) - LH14), base = ab_baseline(f, top, LH14);
	int32_t x = ab_text(f, P(5), base, left, AB_SUB, 0);
	if (card) {
		// .sub2 .lt: 14 x 14, its letter in the card's color, outlined (not the selected card here)
		ab_card_kind_t k = card == 'B' ? AB_CARD_B : card == 'S' ? AB_CARD_SCAN : card == 'E' ? AB_CARD_TEAM : AB_CARD_A;
		ab_letter(x, top, P(14), P(12), card, ab_card_color(k), false);
	}
	if (right != NULL && right[0])
		ab_text(f, P(215) - ab_text_width(f, right, 0), base, right, AB_SUB, 0);
}

void ab_rows(int n, int32_t y0, int32_t y1, int32_t min_h, int32_t *top, int32_t *h)
{
	// .scr>.row { flex: 1 1 auto; max-height: 72px }: each row its min-height plus its 1 px rule (the last has none),
	// then an equal share of what is left, at most 72 px a row
	int32_t natural = 0;
	for (int i = 0; i < n; i++)
		natural += min_h + (i < n - 1 ? P(1) : 0);
	int32_t share = n > 0 && y1 - y0 > natural ? (y1 - y0 - natural) / n : 0;
	int32_t y = y0;
	for (int i = 0; i < n; i++) {
		int32_t hh = min_h + (i < n - 1 ? P(1) : 0) + share;
		if (hh > P(72))
			hh = P(72);
		top[i] = y;
		h[i] = hh;
		y += hh;
	}
}

void ab_row(int32_t y, int32_t h, const char *label, const char *right, bool sel, ab_ctx_t ctx, bool last)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	int32_t inner = h - (last ? 0 : P(1));		// border-bottom: 1px, the last row none
	if (sel)	// the context's fill and a 1 px frame inside, radius 3 (.scr .row.sel)
		ab_box(0, y, P(220), inner, 3, 1, ab_sel_frame(ctx), ab_sel_fill(ctx), true);
	if (!last)
		ab_fill(0, y + h - P(1), P(220), P(1), AB_LN);
	ab_text(fb, P(5), ab_baseline(fb, y + ab_center(inner - P(19)), P(19)), label, AB_TX, 0);
	if (right != NULL && right[0])
		ab_text(f, P(215) - ab_text_width(f, right, 0), ab_baseline(f, y + ab_center(inner - LH14), LH14), right,
			sel ? AB_TX : AB_SUB, 0);
}
