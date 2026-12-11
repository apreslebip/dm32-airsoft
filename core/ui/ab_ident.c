// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The radio's role and the position's settings, kept in one pref byte; the GPS mark and the Fiche's arrow (ab_ident.h)
#include <string.h>
#include "ab_ident.h"
#include "ab_store.h"

const ab_role_t ab_roles[AB_ROLES] = {
	{ "OPE", "Opérateur", "Opérateur", "Team Member" },
	{ "CDG", "Chef de groupe", "Chef", "Team Lead" },
	{ "PC", "PC", "PC", "HQ" },
	{ "TIR", "Tireur d'élite", "Tireur", "Sniper" },
	{ "MED", "Médic", "Médic", "Medic" },
	{ "REC", "Reco", "Reco", "Forward Observer" },
	{ "RTO", "Radio", "Radio", "RTO" },
	{ "K9", "Maître-chien", "Chien", "K9" },
};

int ab_role_atak(const char *atak)
{
	for (int i = 0; i < AB_ROLES; i++)
		if (strcmp(atak, ab_roles[i].atak) == 0)
			return i;
	return -1;
}

const char *const ab_rate_names[AB_RATES] = { "1 min", "2 min", "5 min", "Au PTT" };

int ab_role_find(const char *tag)
{
	for (int i = 0; i < AB_ROLES; i++)
		if (strcmp(tag, ab_roles[i].tag) == 0)
			return i;
	return -1;
}

// AB_PREF_IDENT: bits 0-2 the role, 3 the position sent, 4 on B, 5-6 the rhythm xor AB_RATE_2MIN (a byte never set,
// 0, is the simulator's start: Opérateur, off, A, every 2 minutes)
#define ROLE_MASK	0x07u
#define POS_ON		0x08u
#define POS_B		0x10u
#define RATE_SHIFT	5

static uint8_t get(void) { return ab_pref_get(AB_PREF_IDENT); }
static void put(uint8_t v) { ab_pref_set(AB_PREF_IDENT, v); }

uint8_t ab_ident_role(void) { return (uint8_t)(get() & ROLE_MASK); }
void ab_ident_set_role(uint8_t r) { put((uint8_t)((get() & ~ROLE_MASK) | (r & ROLE_MASK))); }
bool ab_pos_on(void) { return (get() & POS_ON) != 0; }
void ab_pos_set_on(bool on) { put((uint8_t)(on ? get() | POS_ON : get() & ~POS_ON)); }
char ab_pos_card(void) { return (get() & POS_B) ? 'B' : 'A'; }
void ab_pos_set_card(char c) { put((uint8_t)(c == 'B' ? get() | POS_B : get() & ~POS_B)); }
uint8_t ab_pos_rate(void) { return (uint8_t)(((get() >> RATE_SHIFT) & 3u) ^ AB_RATE_2MIN); }
void ab_pos_set_rate(uint8_t r)
{
	put((uint8_t)((get() & ~(3u << RATE_SHIFT)) | (((r ^ AB_RATE_2MIN) & 3u) << RATE_SHIFT)));
}

// --- Shapes, antialiased as the browser draws an SVG: 4 x 4 samples a pixel ---

color_t ab_mix16(color_t fg, color_t bg, unsigned a)
{
	if (a >= 16)
		return fg;
	if (a == 0)
		return bg;
	static const unsigned sh[3] = { 11, 5, 0 }, mx[3] = { 31, 63, 31 };
	unsigned out = 0;
	for (int k = 0; k < 3; k++) {
		unsigned f = ((fg >> sh[k]) & mx[k]) * 255u / mx[k], b = ((bg >> sh[k]) & mx[k]) * 255u / mx[k];
		unsigned v = (f * a + b * (16u - a) + 8u) / 16u;
		out |= (v * mx[k] + 127u) / 255u << sh[k];
	}
	return (color_t)out;
}

void ab_px_blend(int x, int y, color_t fg, unsigned a)
{
	if (a == 0 || x < 0 || y < 0 || x >= gfx_width() || y >= gfx_height())
		return;
	gfx_pixel(x, y, ab_mix16(fg, gfx_get_pixel(x, y), a));
}

typedef bool (*inside_fn)(float x, float y, const void *ctx);

// The pixels of x0..x1, y0..y1 (screen px) whose samples fall inside, blended by how many do
static void aa(int x0, int y0, int x1, int y1, color_t c, inside_fn in, const void *ctx)
{
	for (int y = y0; y <= y1; y++)
		for (int x = x0; x <= x1; x++) {
			unsigned n = 0;
			for (int sy = 0; sy < 4; sy++)
				for (int sx = 0; sx < 4; sx++)
					n += in(x + (sx + 0.5f) / 4.0f, y + (sy + 0.5f) / 4.0f, ctx);
			ab_px_blend(x, y, c, n);
		}
}

// A segment a-b of length l (|b - a|, given: no square root per sample), half width hw, square caps: in its own frame
static bool in_seg(float x, float y, float ax, float ay, float bx, float by, float l, float hw)
{
	float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, px = x - ax, py = y - ay;
	float t = (px * dx + py * dy), v = (px * dy - py * dx);	// t / l along, v / l across
	return t >= -hw * l && t <= l2 + hw * l && v >= -hw * l && v <= hw * l;
}

typedef struct {
	float ox, oy, s;	// the box's origin (screen px) and scale: screen px per unit
} frame_t;

static bool in_gps(float x, float y, const void *ctx)
{
	const frame_t *f = ctx;
	float u = (x - f->ox) / f->s - 6.0f, v = (y - f->oy) / f->s - 6.0f, r2 = u * u + v * v;
	if (r2 <= 1.6f * 1.6f || (r2 >= 3.5f * 3.5f && r2 <= 5.0f * 5.0f))
		return true;
	float au = u < 0 ? -u : u, av = v < 0 ? -v : v;
	return (au <= 0.75f && av >= 4.0f && av <= 6.0f) || (av <= 0.75f && au >= 4.0f && au <= 6.0f);
}

void ab_gps_mark(int32_t x, int32_t top, int32_t size, color_t c)
{
	frame_t f = { x / 128.0f, top / 128.0f, size / 128.0f / 12.0f };
	aa((int)f.ox - 1, (int)f.oy - 1, (int)(f.ox + size / 128.0f) + 1, (int)(f.oy + size / 128.0f) + 1, c, in_gps,
	   &f);
}

typedef struct {
	frame_t f;
	float cs, sn;		// the turn
} arrow_t;

static bool in_arrow(float x, float y, const void *ctx)
{
	const arrow_t *a = ctx;
	// back into the 14 x 14 viewBox: about its center, turned back
	float u = (x - a->f.ox) / a->f.s - 7.0f, v = (y - a->f.oy) / a->f.s - 7.0f;
	float lx = u * a->cs + v * a->sn + 7.0f, ly = -u * a->sn + v * a->cs + 7.0f;
	const float hw = 1.1f;	// stroke-width 2.2
	// the lengths: 7.6 x sqrt(2), 6.5, 6.5
	return in_seg(lx, ly, 2.0f, 12.0f, 9.6f, 4.4f, 10.7480231f, hw) ||
	       in_seg(lx, ly, 4.5f, 3.0f, 11.0f, 3.0f, 6.5f, hw) || in_seg(lx, ly, 11.0f, 3.0f, 11.0f, 9.5f, 6.5f, hw);
}

void ab_dir_arrow(int32_t x, int32_t top, int32_t size, int dir, color_t c)
{
	// the path points NE; rotate(-45deg) for N, +45 each step clockwise
	static const float cs[8] = { 0.70710678f, 1.0f, 0.70710678f, 0.0f, -0.70710678f, -1.0f, -0.70710678f, 0.0f };
	static const float sn[8] = { -0.70710678f, 0.0f, 0.70710678f, 1.0f, 0.70710678f, 0.0f, -0.70710678f, -1.0f };
	int d = dir & 7;
	arrow_t a = { { x / 128.0f, top / 128.0f, size / 128.0f / 14.0f }, cs[d], sn[d] };
	aa((int)a.f.ox - 1, (int)a.f.oy - 1, (int)(a.f.ox + size / 128.0f) + 1, (int)(a.f.oy + size / 128.0f) + 1, c,
	   in_arrow, &a);
}
