// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The design system's components (ab_ds.h), laid out as the simulator's CSS lays them out
#include <stdint.h>
#include <string.h>
#include "ab_ds.h"

#define P(n)		AB_PX(n)
#define LH14		2150
#define LH16		2457		// line-height 1.2 at 16 px (19.1953125)

color_t ab_mix(color_t fg, color_t bg, unsigned pct)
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
	return ab_mix(ctx_color(c), AB_BG, pct[c]);
}

color_t ab_sel_frame(ab_ctx_t c)
{
	static const uint8_t pct[] = { 97, 69, 89, 87 };	// --ba --bb --bs --bgr, over the fill
	return ab_mix(ctx_color(c), ab_sel_fill(c), pct[c]);
}

void ab_title(const char *title)
{
	const ab_font_t *f = &ab_font_r14;
	ab_box(0, 0, P(220), P(24), 3, 0, AB_BG, ab_mix(AB_TX, AB_BG, 7), true);
	// a title longer than the bar is cut with an ellipsis at its padding, never drawn past it
	ab_text_fit(f, P(6), ab_baseline(f, ab_center(P(24) - LH14), LH14), title, AB_SUB, 0, P(214));
}

// The toast's check (TICON: an SVG path M7 13.5 11 17.5 19 8.5 in a 26 x 26 box drawn 34 x 34, stroke 3.2, round
// caps and joins) at x, y: each pixel covered as far as it lies inside the stroke, blended over what is there
static void check(int32_t x, int32_t y, color_t c)
{
	// the points in 1/128 px from the box's top left (34 / 26 of the path's), the stroke's half width
	static const int32_t px[3] = { 1172, 1841, 3180 }, py[3] = { 2260, 2929, 1423 };
	const int32_t hw = 268;		// 1.6 x 34 / 26 px
	int x0 = (int)(x >> 7), y0 = (int)(y >> 7);
	int32_t fx = x & 127, fy = y & 127;
	for (int r = 0; r < 34; r++)
		for (int q = 0; q < 34; q++) {
			// the pixel's center, relative to the box
			int32_t cx = q * 128 + 64 - fx, cy = r * 128 + 64 - fy;
			int64_t best = INT64_MAX;
			for (int k = 0; k < 2; k++) {
				int64_t ax = px[k], ay = py[k], bx = px[k + 1], by = py[k + 1];
				int64_t dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
				int64_t t = ((cx - ax) * dx + (cy - ay) * dy) * 1024 / l2;
				if (t < 0)
					t = 0;
				if (t > 1024)
					t = 1024;
				int64_t ex = cx - (ax + dx * t / 1024), ey = cy - (ay + dy * t / 1024);
				int64_t d2 = ex * ex + ey * ey;
				if (d2 < best)
					best = d2;
			}
			if (best >= (int64_t)(hw + 64) * (hw + 64))
				continue;	// outside the stroke by half a pixel or more: no cover
			int32_t d = 0;	// the distance, 1/128 px (an integer square root)
			while ((int64_t)(d + 1) * (d + 1) <= best)
				d++;
			int32_t cov = hw + 64 - d;	// in 1/128 of a pixel's width, past the edge by half a pixel
			if (cov <= 0)
				continue;
			if (cov > 128)
				cov = 128;
			int gx = x0 + q, gy = y0 + r;
			if (gx < 0 || gx >= 220 || gy < 0 || gy >= 310)
				continue;
			gfx_pixel(gx, gy, ab_mix(c, gfx_get_pixel(gx, gy), (unsigned)(cov * 100 / 128)));
		}
}

// s cut into lines of at most room wide (1/128 px), at spaces, a word wider than a line where it passes it; at most
// max lines, the last one ending in an ellipsis when text is left. Returns the lines
#define TOAST_W	48
static size_t next_cp(const char *s, size_t i)
{
	i++;
	while (s[i] && ((uint8_t)s[i] & 0xC0u) == 0x80u)	// a UTF-8 character's continuation bytes
		i++;
	return i;
}

static int wrap(const ab_font_t *f, const char *s, int32_t room, int max, char out[][TOAST_W])
{
	char buf[TOAST_W + 4];
	int n = 0;
	while (*s == ' ')
		s++;
	while (*s && n < max) {
		size_t fit = 0, word = 0;
		for (size_t k = next_cp(s, 0);; k = next_cp(s, k)) {
			if (k > TOAST_W - 1)
				break;
			memcpy(buf, s, k);
			buf[k] = '\0';
			if (ab_text_width(f, buf, 0) > room)
				break;
			fit = k;
			if (s[k] == ' ' || s[k] == '\0')
				word = k;
			if (s[k] == '\0')
				break;
		}
		if (fit == 0)
			fit = next_cp(s, 0);
		size_t cut = word ? word : fit;
		const char *rest = s + cut;
		while (*rest == ' ')
			rest++;
		if (n == max - 1 && *rest) {
			// the last line and more left: as much as leaves room for the ellipsis
			size_t keep = 0;
			for (size_t k = next_cp(s, 0); s[k - 1] && k + 4 <= TOAST_W; k = next_cp(s, k)) {
				memcpy(buf, s, k);
				memcpy(buf + k, "…", 4);
				if (ab_text_width(f, buf, 0) > room)
					break;
				keep = k;
				if (s[k] == '\0')
					break;
			}
			while (keep > 0 && s[keep - 1] == ' ')
				keep--;
			memcpy(out[n], s, keep);
			memcpy(out[n] + keep, "…", 4);
			return n + 1;
		}
		memcpy(out[n], s, cut);
		out[n++][cut] = '\0';
		s = rest;
	}
	return n;
}

// A toast's lone card letter (A, B, S, E) is the card's chip, as the simulator's CHIP does: after the start, a space or
// a parenthesis, before the end, a space, a closing parenthesis, a comma, a dot or a colon, and not "A qui"
static bool chip_at(const char *s, size_t i)
{
	char c = s[i];
	if (c != 'A' && c != 'B' && c != 'S' && c != 'E')
		return false;
	if (i > 0 && s[i - 1] != ' ' && s[i - 1] != '(')
		return false;
	char n = s[i + 1];
	if (n != '\0' && n != ' ' && n != ')' && n != ',' && n != '.' && n != ':')
		return false;
	return !(strncmp(s + i + 1, " qui", 4) == 0 || strncmp(s + i + 1, " QUI", 4) == 0);
}

static ab_card_kind_t chip_kind(char c)
{
	return c == 'A' ? AB_CARD_A : c == 'B' ? AB_CARD_B : c == 'S' ? AB_CARD_SCAN : AB_CARD_TEAM;
}

// One toast line centered in the 140 px box, its chips drawn as chips (16 px, 4 px after); the text between in fg
static void chip_line(const ab_font_t *f, int32_t lh, int32_t top, const char *s, color_t fg)
{
	size_t len = strlen(s);
	if (len < 2) {
		ab_text(f, P(40) + ab_center(P(140) - ab_text_width(f, s, 0)), ab_baseline(f, top, lh), s, fg, 0);
		return;
	}
	int32_t w = 0;
	size_t from = 0;
	char buf[TOAST_W + 4];
	for (size_t i = 0; i <= len; i++) {
		bool chip = i < len && chip_at(s, i);
		if (i < len && !chip)
			continue;
		memcpy(buf, s + from, i - from);
		buf[i - from] = '\0';
		w += ab_text_width(f, buf, 0);
		if (chip)
			w += P(16) + P(4);
		from = i + 1;
	}
	int32_t x = P(40) + ab_center(P(140) - w), base = ab_baseline(f, top, lh);
	from = 0;
	for (size_t i = 0; i <= len; i++) {
		bool chip = i < len && chip_at(s, i);
		if (i < len && !chip)
			continue;
		memcpy(buf, s + from, i - from);
		buf[i - from] = '\0';
		x = ab_text(f, x, base, buf, fg, 0);
		if (chip) {
			int32_t lt = top + (base - ab_baseline(&ab_font_r14, top, LH14));
			ab_letter(x, lt, s[i], ab_card_color(chip_kind(s[i])));
			x += P(16) + P(4);
		}
		from = i + 1;
	}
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
	// the title (.hud b, 18.4 px apart) and the line under it (.hud span) wrap at spaces in 124 px (140 less the
	// padding). The simulator lets the box grow: up to three lines and eight, so the box stays on the screen, the
	// last one ending in an ellipsis when more is left
	static char tl[3][TOAST_W], bl[8][TOAST_W];
	int nt = wrap(fb, title, P(124), 3, tl), nb = wrap(f, line, P(124), 8, bl);
	if (nt == 0)
		tl[nt++][0] = '\0';
	int32_t lh16 = P(18) + P(2) / 5;	// 18.4 px
	int32_t ih = refused ? P(40) : P(34), th = nt * lh16, lh = nb * LH14;
	int32_t ch = ih + P(5) + th + (nb ? P(5) + lh : 0);
	int32_t h = ch + P(24) < P(120) ? P(120) : ch + P(24);
	int32_t x = P(40), y = ab_center(P(310) - h) * 2 / 2;
	ab_box(x, y, P(140), h, 4, 0, AB_BG, ab_mix(AB_TX, AB_BG, 10), true);
	int32_t top = y + ab_center(h - ch);
	// a refusal's ✕ (40 px, red), or the check drawn 34 px in the context's color (.tic, no disc)
	if (refused)
		ab_text(fi, x + ab_center(P(140) - ab_text_width(fi, "✕", 0)), ab_baseline(fi, top, ih), "✕", AB_RED, 0);
	else
		check(x + ab_center(P(140) - P(34)), top, ctx_color(ctx));
	top += ih + P(5);
	// the title takes the context's color where the simulator's class colors text (.scr .a blue, .g green): A and
	// the apps; the text color for B, the scan and a refusal
	color_t tc = !refused && (ctx == AB_CTX_A || ctx == AB_CTX_APPS) ? ctx_color(ctx) : AB_TX;
	for (int i = 0; i < nt; i++) {
		chip_line(fb, lh16, top + i * lh16, tl[i], tc);
	}
	top += th + P(5);
	for (int i = 0; i < nb; i++)
		chip_line(f, LH14, top + i * LH14, bl[i], AB_SUB);
}

void ab_toast_text(const char *text, ab_ctx_t ctx)
{
	// as the simulator's TOASTH: "Title · line" or "Title : line"; a refusal (its first words) is red with a cross
	static const char *const refusals[] = { "Pas de", "Hors bande", "Verrouillé", "Rien sous A", "A est en FM",
						"Message vide", "Cocher une liste", "Molette : canal FM", "Pas envoyée" };
	// the radio's own toasts are its one-byte text (Latin-1, text alternates): as UTF-8 first, to cut and compare
	char u8[96];
	ab_text_utf8(text, u8, sizeof u8);
	text = u8;
	bool refused = false;
	for (size_t i = 0; i < sizeof refusals / sizeof refusals[0]; i++)
		if (strncmp(text, refusals[i], strlen(refusals[i])) == 0)
			refused = true;
	char title[48], line[96];	// up to what ab_toast wraps: the rest is cut there with an ellipsis
	const char *cut = strstr(text, " · "), *cut2 = strstr(text, " : ");
	size_t skip = 4;		// " · " is 4 bytes (the dot is two), " : " three
	if (cut == NULL || (cut2 != NULL && cut2 < cut)) {
		cut = cut2;
		skip = 3;
	}
	size_t n = cut != NULL ? (size_t)(cut - text) : strlen(text);
	if (n >= sizeof title)
		n = sizeof title - 1;
	while (n > 0 && ((uint8_t)text[n] & 0xC0u) == 0x80u)	// cut at a whole character
		n--;
	memcpy(title, text, n);
	title[n] = '\0';
	line[0] = '\0';
	if (cut != NULL)
		ab_text_utf8(cut + skip, line, sizeof line);
	ab_toast(title, line, ctx, refused);
}

void ab_sub(int32_t y, const char *left, char card, const char *right)
{
	const ab_font_t *f = &ab_font_r14;
	ab_fill(0, y + P(21), P(220), P(1), AB_LN);
	// each side centered in the line; a side holding the card's letter is a pixel taller, its text half a pixel lower
	int32_t top = y + ab_center(P(21) - LH14), base = ab_baseline(f, top, LH14);
	int32_t ltop = card ? y + ab_center(P(21) - LH14 - AB_LT_RISE) + AB_LT_RISE : top;
	// the left words cut with an ellipsis before the right ones and the letter (.sub2>span, text-overflow: ellipsis)
	int32_t rx = right != NULL && right[0] ? P(215) - ab_text_width(f, right, 0) : P(215);
	int32_t x = ab_text_fit(f, P(5), ab_baseline(f, ltop, LH14), left, AB_SUB, 0, rx - (card ? P(16) : 0));
	if (card) {
		// .sub2 .lt: the card's letter after the words (16 x 16, filled)
		ab_card_kind_t k = card == 'B' ? AB_CARD_B : card == 'S' ? AB_CARD_SCAN : card == 'E' ? AB_CARD_TEAM : AB_CARD_A;
		ab_letter(x, ltop, card, ab_card_color(k));
	}
	if (right != NULL && right[0])
		ab_text(f, P(215) - ab_text_width(f, right, 0), base, right, AB_SUB, 0);
}

void ab_rows(int n, int32_t y0, int32_t y1, int32_t min_h, int32_t *top, int32_t *h)
{
	// .scr.scr :is(.row,.lr,.msg) { height: 46px }: one fixed height, its rule inside, never stretched; the rows stack
	// from the top and the space left stays empty
	(void)y1;
	(void)min_h;
	for (int i = 0; i < n; i++) {
		top[i] = y0 + i * P(46);
		h[i] = P(46);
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
