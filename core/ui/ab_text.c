// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Text and boxes drawn the way the web simulator's browser draws them (ab_text.h)
#include <string.h>
#include "ab_text.h"
#include "font.h"

// Whole pixel nearest to a 1/128 px position (Chrome's pixel snapping), halves up
static inline int snap(int32_t v) { return (int)((v + 64) >> 7); }

// a/15 of fg over bg, per 8-bit channel, back to RGB565
static color_t mix(color_t fg, color_t bg, unsigned a)
{
	if (a >= 15)
		return fg;
	if (a == 0)
		return bg;
	unsigned fr = (fg >> 11) * 255u / 31u, fgg = ((fg >> 5) & 63u) * 255u / 63u, fb = (fg & 31u) * 255u / 31u;
	unsigned br = (bg >> 11) * 255u / 31u, bgg = ((bg >> 5) & 63u) * 255u / 63u, bb = (bg & 31u) * 255u / 31u;
	unsigned r = (fr * a + br * (15u - a) + 7u) / 15u, g = (fgg * a + bgg * (15u - a) + 7u) / 15u;
	unsigned b = (fb * a + bb * (15u - a) + 7u) / 15u;
	return RGB565(r, g, b);
}

// Weighted in 16ths: a over the rest, wb of b, wf of f (wb + wf <= 16)
static color_t mix3(color_t a, color_t b, unsigned wb, color_t f, unsigned wf)
{
	unsigned wa = 16u - wb - wf, out = 0;
	static const unsigned sh[3] = { 11, 5, 0 }, mx[3] = { 31, 63, 31 };
	for (int k = 0; k < 3; k++) {
		unsigned va = (a >> sh[k]) & mx[k], vb = (b >> sh[k]) & mx[k], vf = (f >> sh[k]) & mx[k];
		unsigned v8 = ((va * wa + vb * wb + vf * wf) * 255u / mx[k] + 8u) / 16u;
		out |= (v8 * mx[k] + 127u) / 255u << sh[k];
	}
	return (color_t)out;
}

static void blend_px(int x, int y, color_t fg, unsigned a)
{
	if (a == 0 || x < 0 || y < 0 || x >= gfx_width() || y >= gfx_height())
		return;
	gfx_pixel(x, y, a >= 15 ? fg : mix(fg, gfx_get_pixel(x, y), a));
}

// font.h's glyph bytes (0x80 on) as the characters they stand for (tools/i18n.py): ellipsis, dot, arrow, degree, share,
// download, reply, up, down
static const uint16_t glyph_cps[] = { 0x2026, 0x00B7, 0x2192, 0x00B0, 0x2912, 0x2913, 0x21A9, 0x2191, 0x2193 };

// The next character of s and its bytes *n. Our sources are UTF-8, but the radio's text is one byte a character
// (tools/i18n.py, codeplug.c): the French catalog, codeplug names and received messages are Latin-1, with font.h's glyph
// bytes and text alternates. So a valid two- or three-byte UTF-8 sequence is one character, and any other byte is one
// of its own: ASCII, a glyph byte or a Latin-1 letter. Text alternates ({longest|shorter}) draw their first form, as
// gfx does: their marks and the other forms are 0, nothing drawn
static uint32_t next_char(const char *s, int *n)
{
	const uint8_t *u = (const uint8_t *)s;
	*n = 1;
	if (u[0] == (uint8_t)TEXT_ALT_NEXT[0]) {
		while (u[*n] != '\0' && u[*n] != (uint8_t)TEXT_ALT_CLOSE[0])
			(*n)++;
		if (u[*n] != '\0')
			(*n)++;
		return 0;
	}
	if (u[0] == (uint8_t)TEXT_ALT_OPEN[0] || u[0] == (uint8_t)TEXT_ALT_CLOSE[0])
		return 0;
	if (u[0] >= 0xC2u && u[0] <= 0xDFu && (u[1] & 0xC0u) == 0x80u) {
		*n = 2;
		return (uint32_t)(u[0] & 0x1Fu) << 6 | (u[1] & 0x3Fu);
	}
	if ((u[0] & 0xF0u) == 0xE0u && (u[1] & 0xC0u) == 0x80u && (u[2] & 0xC0u) == 0x80u) {
		uint32_t cp = (uint32_t)(u[0] & 0x0Fu) << 12 | (uint32_t)(u[1] & 0x3Fu) << 6 | (u[2] & 0x3Fu);
		if (cp >= 0x800u) {
			*n = 3;
			return cp;
		}
	}
	if (u[0] >= GLYPH_FIRST_EXTRA && u[0] < GLYPH_FIRST_EXTRA + sizeof glyph_cps / sizeof glyph_cps[0])
		return glyph_cps[u[0] - GLYPH_FIRST_EXTRA];
	return u[0];
}

// The glyph's slot among ab_font_cps, or -1
static int slot(uint32_t cp)
{
	int lo = 0, hi = (int)ab_font_ncp - 1;
	while (lo <= hi) {
		int mid = (lo + hi) / 2;
		if (ab_font_cps[mid] == cp)
			return mid;
		if (ab_font_cps[mid] < cp)
			lo = mid + 1;
		else
			hi = mid - 1;
	}
	return -1;
}

// The slot cp is drawn with: its own, else a Latin-1 letter without its accent (font_fold: Á is A, ñ is n), the arrows
// the fonts lack as the plain ones, '?' for the rest
static int glyph_slot(uint32_t cp)
{
	int k = slot(cp);
	if (k >= 0)
		return k;
	if (cp >= 0xA0u && cp <= 0xFFu)
		k = slot((uint8_t)font_fold((char)cp));
	else if (cp == 0x2912u)
		k = slot(0x2191u);
	else if (cp == 0x2913u)
		k = slot(0x2193u);
	else if (cp == 0x21A9u)
		k = slot(0x2190u);
	return k >= 0 ? k : slot('?');
}

size_t ab_text_utf8(const char *s, char *out, size_t cap)
{
	size_t o = 0;
	while (*s && cap > 0) {
		int n;
		uint32_t cp = next_char(s, &n);
		uint8_t b[3];
		size_t k;
		if (cp == 0)
			k = 0;
		else if (cp < 0x80u)
			b[0] = (uint8_t)cp, k = 1;
		else if (cp < 0x800u)
			b[0] = (uint8_t)(0xC0u | cp >> 6), b[1] = (uint8_t)(0x80u | (cp & 0x3Fu)), k = 2;
		else
			b[0] = (uint8_t)(0xE0u | cp >> 12), b[1] = (uint8_t)(0x80u | (cp >> 6 & 0x3Fu)),
			b[2] = (uint8_t)(0x80u | (cp & 0x3Fu)), k = 3;
		if (o + k >= cap)
			break;		// a whole character or none
		memcpy(out + o, b, k);
		o += k;
		s += n;
	}
	if (cap > 0)
		out[o] = '\0';
	return o;
}

int32_t ab_baseline_at(int32_t top, int32_t above);

// The baseline of a line box, from the font's whole-pixel metrics (Chrome rounds them); ab_text paints it on the
// pixel row it falls in (measured against the simulator's screenshots)
int32_t ab_baseline_raw(const ab_font_t *f, int32_t top, int32_t lh)
{
	return top + (lh - AB_U(f->asc) - AB_U(f->desc)) / 2 + AB_U(f->asc);
}

// Where Chrome paints a line's text: the line's top on its nearest pixel where it is on the screen (text, unlike
// boxes, is not snapped through its parents), then the baseline's offset in the line cut to a whole pixel (measured
// against the simulator's screenshots)
int32_t ab_baseline(const ab_font_t *f, int32_t top, int32_t lh)
{
	return ab_baseline_at(top, ab_baseline_raw(f, top, lh) - top);
}

int32_t ab_baseline_at(int32_t top, int32_t above)
{
	return (int32_t)snap(top) * 128 + (above & ~127);
}

// A run's width as the layout takes it: its glyph advances added up, rounded up to Chrome's layout unit (1/64 px,
// LayoutUnit::FromFloatCeil), so the run after it starts where Chrome starts it
static int32_t run_width(int32_t w4096)
{
	return w4096 <= 0 ? w4096 / 32 : ((w4096 + 63) / 64) * 2;
}

int32_t ab_text_width(const ab_font_t *f, const char *s, int32_t ls)
{
	int32_t w = 0;
	while (*s) {
		int n;
		if (next_char(s, &n) != 0)
			w += (int32_t)f->adv + ls * 32;
		s += n;
	}
	return run_width(w);
}

int32_t ab_text(const ab_font_t *f, int32_t x0, int32_t base, const char *s, color_t fg, int32_t ls)
{
	int by = (int)(base >> 7);
	int32_t x = x0 * 32, w = 0;	// the pen, 1/4096 px
	static const uint8_t same[16] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 };
	const uint8_t *tone = same;	// the text color's coverage curve, if it has one (ab_tones)
	for (int i = 0; i < ab_ntones; i++)
		if (ab_tones[i].fg == fg)
			tone = ab_tones[i].lut;
	while (*s) {
		int n;
		uint32_t cp = next_char(s, &n);
		s += n;
		if (cp == 0)
			continue;
		int k = glyph_slot(cp);
		// the pen's whole pixel and the nearest drawn phase (a phase past the last is the next pixel's first)
		int32_t px = x >> 12;
		int ph = (int)(((x & 4095) * f->phases + 2048) >> 12);
		if (ph >= f->phases) {
			px++;
			ph = 0;
		}
		const ab_glyph_t *g = &f->glyphs[ph * ab_font_ncp + k];
		const uint8_t *b = f->bits + g->off;
		int stride = (g->w + 1) / 2;
		for (int r = 0; r < g->h; r++)
			for (int c = 0; c < g->w; c++) {
				uint8_t v = b[r * stride + c / 2];
				blend_px((int)px + g->x + c, by + g->y + r, fg, tone[(c & 1) ? v & 15u : v >> 4]);
			}
		x += (int32_t)f->adv + ls * 32;
		w += (int32_t)f->adv + ls * 32;
	}
	return x0 + run_width(w);
}

// Every box and line is snapped where it is on the screen: with the positions worked out as Chrome works them out
// (ab_center), its rounding to the nearest pixel lands everything where the browser paints it
static int snap_x(int32_t v) { return snap(v); }
static int snap_y(int32_t v) { return snap(v); }

int32_t ab_center(int32_t extra)
{
	return (extra + 2) / 4 * 2;
}

void ab_fill(int32_t x, int32_t y, int32_t w, int32_t h, color_t c)
{
	int x0 = snap_x(x), y0 = snap_y(y), x1 = snap_x(x + w), y1 = snap_y(y + h);
	if (x1 > x0 && y1 > y0)
		gfx_fill(x0, y0, x1 - x0, y1 - y0, c);
}

// Coverage (0..16) of pixel px, py by a rounded rectangle x0..x1, y0..y1 with radius r (pixels, floats as 1/16):
// 4 x 4 samples
static unsigned rr_cover(int px, int py, int x0, int y0, int x1, int y1, int r)
{
	unsigned n = 0;
	for (int sy = 0; sy < 4; sy++)
		for (int sx = 0; sx < 4; sx++) {
			int fx = px * 16 + sx * 4 + 2, fy = py * 16 + sy * 4 + 2;	// sample, 1/16 px
			int ax = x0 * 16, ay = y0 * 16, bx = x1 * 16, by = y1 * 16, rr = r * 16;
			if (fx < ax || fx >= bx || fy < ay || fy >= by)
				continue;
			int cx = fx < ax + rr ? ax + rr : fx > bx - rr ? bx - rr : fx;
			int cy = fy < ay + rr ? ay + rr : fy > by - rr ? by - rr : fy;
			int dx = fx - cx, dy = fy - cy;
			if (dx * dx + dy * dy <= rr * rr)
				n++;
		}
	return n;
}

void ab_box(int32_t x, int32_t y, int32_t w, int32_t h, int r, int bw, color_t border, color_t fill, bool filled)
{
	ab_box_c(x, y, w, h, r, bw, border, fill, filled, AB_CORNERS);
}

void ab_box_c(int32_t x, int32_t y, int32_t w, int32_t h, int r, int bw, color_t border, color_t fill, bool filled,
	      uint8_t corners)
{
	int x0 = snap_x(x), y0 = snap_y(y), x1 = snap_x(x + w), y1 = snap_y(y + h);
	if (x1 <= x0 || y1 <= y0)
		return;
	int ir = r - bw < 0 ? 0 : r - bw;
	for (int py = y0; py < y1; py++) {
		bool corner_row = py < y0 + r || py >= y1 - r;
		if (!corner_row) {	// a straight row: the border's sides and the fill, solid
			if (bw > 0) {
				gfx_fill(x0, py, bw, 1, border);
				gfx_fill(x1 - bw, py, bw, 1, border);
			}
			if (filled && x1 - x0 > 2 * bw)
				gfx_fill(x0 + bw, py, x1 - x0 - 2 * bw, 1, fill);
			continue;
		}
		for (int px = x0; px < x1; px++) {
			bool left = px < x0 + r, top = py < y0 + r;
			uint8_t which = top ? (left ? AB_TL : AB_TR) : (left ? AB_BL : AB_BR);
			bool corner = (left || px >= x1 - r) && corner_row && (corners & which);
			if (!corner) {
				bool edge = py < y0 + bw || py >= y1 - bw || px < x0 + bw || px >= x1 - bw;
				if (edge && bw > 0)
					gfx_pixel(px, py, border);
				else if (filled)
					gfx_pixel(px, py, fill);
				continue;
			}
			unsigned out, in;
			if (r == 2 && bw == 1) {
				// Chrome's own corner, measured on the simulator's 16 px letters: sharper than a sampled circle,
				// its border ring 0.3 inside the corner (16ths: outer coverage, then the fill's)
				static const uint8_t o2[2][2] = { { 2, 14 }, { 14, 16 } }, i2[2][2] = { { 0, 0 }, { 0, 11 } };
				int cx = px < x0 + r ? px - x0 : x1 - 1 - px, cy = py < y0 + r ? py - y0 : y1 - 1 - py;
				out = o2[cy][cx];
				in = i2[cy][cx];
			} else {
				out = rr_cover(px, py, x0, y0, x1, y1, r);
				in = bw > 0 ? rr_cover(px, py, x0 + bw, y0 + bw, x1 - bw, y1 - bw, ir) : out;
			}
			// the border over the ring (out - in of 16), the fill over the inside (in), what was there over the rest
			unsigned wb = bw > 0 ? out - in : 0, wf = filled ? (bw > 0 ? in : out) : 0;
			if (wb + wf > 0)
				gfx_pixel(px, py, mix3(gfx_get_pixel(px, py), border, wb, fill, wf));
		}
	}
}

int32_t ab_text_fit(const ab_font_t *f, int32_t x, int32_t base, const char *s, color_t fg, int32_t ls, int32_t right)
{
	if (x + ab_text_width(f, s, ls) <= right)
		return ab_text(f, x, base, s, fg, ls);
	// text-overflow: ellipsis: as many characters as leave room for the ellipsis, then the ellipsis
	int32_t room = right - x - ab_text_width(f, "…", ls);
	char buf[64];
	size_t n = 0, keep = 0;
	int32_t w = 0;
	while (s[n] != '\0' && n + 4 < sizeof buf) {
		int k;
		int32_t cw = next_char(s + n, &k) != 0 ? (int32_t)f->adv / 32 + ls : 0;
		if (w + cw > room)
			break;
		w += cw;
		n += (size_t)k;
		keep = n;
	}
	memcpy(buf, s, keep);
	memcpy(buf + keep, "…", 4);	// three bytes and the terminator
	return ab_text(f, x, base, buf, fg, ls);
}

void ab_clip(int32_t x, int32_t y, int32_t w, int32_t h)
{
	int x0 = snap(x), y0 = snap(y);
	gfx_clip(x0, y0, snap(x + w) - x0, snap(y + h) - y0);
}
