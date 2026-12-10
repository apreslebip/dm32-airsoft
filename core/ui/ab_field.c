// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The field screens' shared pieces (ab_field.h), laid out as the simulator's CSS lays them out
#include <stdio.h>
#include <string.h>
#include "ab_field.h"

#define P(n)		AB_PX(n)

static int px(int32_t v) { return (int)((v + 64) >> 7); }

color_t abf_card_color(char card)
{
	return card == 'B' ? AB_AMBER : AB_BLUE;
}

void abf_chip(int32_t x, int32_t top, int32_t w, const ab_font_t *f, char c, bool filled, int32_t ty)
{
	color_t col = abf_card_color(c);
	filled = true;		// .scr .lt.a / .lt.b: filled on every screen
	ab_box(x, top, w, w, 2, 1, col, col, filled);
	char s[2] = { c, 0 };
	int32_t gw = ab_text_width(f, s, 0);
	ab_text(f, x + ab_center(w - gw), ab_baseline(f, top + ty, w - P(2)), s, filled ? AB_BFG : col, 0);
}

// A lone A or B at s[i]: after the start, a space or "(" and "·", before the end, a space, ")", ",", ".", ":", and
// not "A qui"
static bool lone(const char *s, size_t i)
{
	if (s[i] != 'A' && s[i] != 'B')
		return false;
	if (i > 0 && s[i - 1] != ' ' && s[i - 1] != '(')
		return false;
	char n = s[i + 1];
	if (n != 0 && n != ' ' && n != ')' && n != ',' && n != '.' && n != ':')
		return false;
	return strncmp(s + i + 1, " qui", 4) != 0;
}

static int32_t rich(const ab_font_t *f, int32_t x, int32_t top, int32_t lh, const char *s, color_t c, bool filled,
		    int32_t mr, bool draw)
{
	char run[64];
	size_t n = 0;
	// a chip stands a pixel above the line's text (its own line is 16 px: .scr .lt { line-height: 16px })
	int32_t base = ab_baseline(f, top, lh), chip_top = top + ab_center(lh - P(16)) - AB_LT_RISE;
	for (size_t i = 0;; i++) {
		bool chip = s[i] != 0 && lone(s, i);
		if (s[i] == 0 || chip) {
			run[n] = 0;
			if (n) {
				if (draw)
					x = ab_text(f, x, base, run, c, 0);
				else
					x += ab_text_width(f, run, 0);
			}
			n = 0;
			if (s[i] == 0)
				break;
			if (draw)
				abf_chip(x, chip_top, P(16), f, s[i], filled, P(2));
			x += P(16) + mr;
			continue;
		}
		if (n < sizeof run - 1)
			run[n++] = s[i];
	}
	return x;
}

int32_t abf_rich(const ab_font_t *f, int32_t x, int32_t top, int32_t lh, const char *s, color_t c, bool filled,
		 int32_t mr)
{
	return rich(f, x, top, lh, s, c, filled, mr, true);
}

int32_t abf_rich_w(const ab_font_t *f, const char *s, int32_t mr)
{
	return rich(f, 0, 0, ABF_LH14, s, 0, false, mr, false);
}

void abf_fq(uint32_t hz, char main[12], char sub[4])
{
	// FQ: to the nearest 6.25 kHz, then the MHz, the kHz and the last two digits (tens of Hz)
	uint32_t v = (hz / 10u + 312u) / 625u * 625u;
	snprintf(main, 12, "%lu.%03lu", (unsigned long)(v / 100000u), (unsigned long)(v / 100u % 1000u));
	snprintf(sub, 4, "%02lu", (unsigned long)(v % 100u));
}

int32_t abf_freq(const ab_font_t *f, int32_t x, int32_t base, const char *main, const char *sub, color_t c)
{
	x = ab_text(f, x, base, main, c, 0);
	if (sub != NULL && sub[0])
		x = ab_text(&ab_font_r14, x + P(1), base, sub, AB_SUB, 0);
	return x;
}

int32_t abf_freq_w(const ab_font_t *f, const char *main, const char *sub)
{
	int32_t w = ab_text_width(f, main, 0);
	if (sub != NULL && sub[0])
		w += P(1) + ab_text_width(&ab_font_r14, sub, 0);
	return w;
}

int32_t abf_sum(int32_t y, int n, const char *const *labels, const char *const *values, const char *const *subs)
{
	const ab_font_t *f = &ab_font_r14;
	int32_t lw = 0;
	for (int i = 0; i < n; i++) {
		int32_t w = ab_text_width(f, labels[i], 0);
		if (w > lw)
			lw = w;
	}
	int32_t top = y + P(3);
	for (int i = 0; i < n; i++) {
		// a value holding a chip makes its row a pixel taller and its text a pixel lower; the label stays at the top
		bool chip = false;
		for (size_t k = 0; values[i][k]; k++)
			chip = chip || lone(values[i], k);
		int32_t rise = chip ? AB_LT_RISE : 0, base = ab_baseline(f, top + rise, ABF_LH14);
		ab_text(f, P(5), ab_baseline(f, top, ABF_LH14), labels[i], AB_SUB, 0);
		int32_t x = abf_rich(f, P(5) + lw + P(6), top + rise, ABF_LH14, values[i], AB_TX, false, P(3));
		if (subs != NULL && subs[i] != NULL && subs[i][0])
			ab_text(f, x + P(1), base, subs[i], AB_SUB, 0);
		top += ABF_LH14 + rise;
	}
	ab_fill(0, top + P(3), P(220), P(1), AB_LN);	// border-bottom
	return top + P(4);
}

int32_t abf_lr(int32_t y, int32_t h, bool sel, ab_ctx_t ctx, bool last)
{
	int32_t inner = h - (last ? 0 : P(1));
	if (sel)
		ab_box(0, y, P(220), inner, 3, 1, ab_sel_frame(ctx), ab_sel_fill(ctx), true);
	if (!last)
		ab_fill(0, y + h - P(1), P(220), P(1), AB_LN);
	return ab_baseline(&ab_font_b16, y + ab_center(inner - P(19)), P(19));
}

void abf_prog(int32_t x, int32_t y, int32_t w, int permille, color_t c)
{
	ab_box(x, y, w, P(8), 4, 0, AB_LN, AB_LN, true);
	if (permille > 1000)
		permille = 1000;
	if (permille > 0)
		ab_box(x, y, w * permille / 1000, P(8), 4, 0, c, c, true);
}

void abf_lines(int32_t top, int32_t lh, const char *const *lines, int n, color_t c, bool center)
{
	const ab_font_t *f = &ab_font_r14;
	for (int i = 0; i < n; i++) {
		int32_t x = center ? ab_center(P(220) - ab_text_width(f, lines[i], 0)) : P(5);
		ab_text(f, x, ab_baseline(f, top + lh * i, lh), lines[i], c, 0);
	}
}

int abf_wrap(const ab_font_t *f, int32_t x, int32_t top, int32_t w, int32_t lh, const char *s, color_t c, bool draw)
{
	char line[96];
	int lines = 0;
	size_t n = 0;
	const char *p = s;
	while (*p) {
		// the next word, with the space before it when the line has words
		const char *e = p;
		while (*e == ' ')
			e++;
		while (*e && *e != ' ')
			e++;
		char cand[96];
		size_t wl = (size_t)(e - p);
		if (n == 0)
			while (*p == ' ')
				p++, wl--;
		if (n + wl >= sizeof cand)
			break;
		memcpy(cand, line, n);
		memcpy(cand + n, p, wl);
		cand[n + wl] = 0;
		if (n > 0 && ab_text_width(f, cand, 0) > w) {
			line[n] = 0;
			if (draw)
				ab_text(f, x, ab_baseline(f, top + lh * lines, lh), line, c, 0);
			lines++;
			n = 0;
			continue;	// the word starts the next line
		}
		memcpy(line, cand, n + wl);
		n += wl;
		p = e;
	}
	if (n > 0) {
		line[n] = 0;
		if (draw)
			ab_text(f, x, ab_baseline(f, top + lh * lines, lh), line, c, 0);
		lines++;
	}
	return lines;
}

void abf_tri(int32_t x, int32_t top, int32_t h, bool left, color_t c)
{
	int x0 = px(x), y0 = px(top), hh = px(h);
	int w = hh * 7 / 8;
	for (int r = 0; r < hh; r++) {
		int d = r < hh / 2 ? r : hh - 1 - r;	// distance from the tip's row edge
		int len = w * (2 * d + 1) / hh;
		if (len < 1)
			len = 1;
		if (left)
			gfx_fill(x0 + w - len, y0 + r, len, 1, c);
		else
			gfx_fill(x0, y0 + r, len, 1, c);
	}
}

// A thick line by stamping squares along it
static void thick(int x0, int y0, int x1, int y1, int t, color_t c)
{
	int dx = x1 - x0, dy = y1 - y0, n = (dx < 0 ? -dx : dx) > (dy < 0 ? -dy : dy) ? (dx < 0 ? -dx : dx) :
		(dy < 0 ? -dy : dy);
	if (n == 0)
		n = 1;
	for (int i = 0; i <= n; i++)
		gfx_fill(x0 + dx * i / n - t / 2, y0 + dy * i / n - t / 2, t, t, c);
}

void abf_arrow(int32_t cx, int32_t cy, int32_t size, int dir, color_t c)
{
	// unit vectors of the eight directions, screen y down, x 100
	static const int8_t ux[8] = { 0, 71, 100, 71, 0, -71, -100, -71 }, uy[8] = { -100, -71, 0, 71, 100, 71, 0, -71 };
	int x = px(cx), y = px(cy), l = px(size) / 2, t = 4;
	int d = dir & 7;
	int hx = x + ux[d] * l / 100, hy = y + uy[d] * l / 100;
	thick(x - ux[d] * l / 100, y - uy[d] * l / 100, hx, hy, t, c);
	// the head: two strokes back from the tip, 45 degrees either side
	int a = (d + 3) & 7, b = (d + 5) & 7, hl = l * 2 / 3;
	thick(hx, hy, hx + ux[a] * hl / 100, hy + uy[a] * hl / 100, t, c);
	thick(hx, hy, hx + ux[b] * hl / 100, hy + uy[b] * hl / 100, t, c);
}

int32_t abf_chevron(const ab_font_t *f, int32_t x, int32_t base, color_t c)
{
	// as wide as a character of f; its point at the middle of the x height
	int32_t w = ab_text_width(f, " ", 0);
	int x0 = px(x + w / 3), b = px(base), h = f == &ab_font_b16 ? 8 : 7;
	int top = b - h - 1, t = f == &ab_font_b16 ? 2 : 1;
	thick(x0, top, x0 + h / 2, top + h / 2, t, c);
	thick(x0 + h / 2, top + h / 2, x0, top + h, t, c);
	return x + w;
}
