// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// Home, laid out as the simulator's CSS lays it out (ab_home.h). Every length is the CSS one in 1/128 px; the comments
// name the rule it comes from in dm32/index.html.
#include <string.h>
#ifdef AB_TRACE
#include <stdio.h>
#endif
#include "ab_home.h"
#include "ab_text.h"

#define P(n)		AB_PX(n)
#define LH14		2150		// line-height 1.2 at 14 px: 16.8 px as Chrome's layout unit holds it (16.796875)
#define CARD_X		P(4)		// .card { margin: 4px 4px 0 }
#define CARD_W		P(212)
#define IN_X		P(11)		// border 1 + padding 6
#define IN_W		P(198)
#define BAR_H		P(24)		// .bb { height: 24px }
#define SCR_H		P(310)

// A line box: its height and where the baseline sits in it, for a strut (the block's font and line height) and an
// optional inline run in another font and line height (CSS 2 10.8: half-leading above and below each)
void lb_above_below(const ab_font_t *f, int32_t lh, int32_t *above, int32_t *below)
{
	int32_t half = (lh - AB_U(f->asc) - AB_U(f->desc)) / 2;
	*above = AB_U(f->asc) + half;
	*below = lh - *above;
}

line_t line_box(const ab_font_t *f, int32_t lh, const ab_font_t *f2, int32_t lh2)
{
	int32_t a, b;
	lb_above_below(f, lh, &a, &b);
	if (f2 != NULL) {
		int32_t a2, b2;
		lb_above_below(f2, lh2, &a2, &b2);
		if (a2 > a)
			a = a2;
		if (b2 > b)
			b = b2;
	}
	return (line_t){ a + b, a };
}

// .lt: the card's letter, w x w with a 1 px border and radius 2, its text centered, in a 14 px line (line-height 1.2)
// from line_top. An inline box: the line's top snapped, then its offset in the line rounded (measured on the
// simulator: 0.4 below the line's top paints on it, 0.9 a pixel lower)
void ab_letter(int32_t x, int32_t line_top, int32_t w, int32_t lh, char c, color_t col, bool filled)
{
	const ab_font_t *f = &ab_font_r14;
	int32_t a, b, la, lbw;
	lb_above_below(f, lh, &a, &b);
	lb_above_below(f, LH14, &la, &lbw);
	int32_t off = la - P(1) - a;		// the letter's baseline on the line's: its border, then its own line box
	int32_t top = ab_baseline_at(line_top, off + P(0.5));
	ab_box(x, top, w, w, 2, 1, col, col, filled);
	char s[2] = { c, 0 };
	ab_text(f, x + P(1) + ab_center(w - P(2) - (int32_t)(f->adv / 32)), ab_baseline(f, line_top, LH14), s,
		filled ? AB_BFG : col, 0);
}

color_t ab_card_color(ab_card_kind_t k)
{
	return k == AB_CARD_A ? AB_BLUE : k == AB_CARD_B ? AB_AMBER : k == AB_CARD_SCAN ? AB_VIOLET : AB_GREEN;
}

static char card_letter(ab_card_kind_t k)
{
	return k == AB_CARD_A ? 'A' : k == AB_CARD_B ? 'B' : k == AB_CARD_SCAN ? 'S' : 'E';
}

// .hd: the letter, the list's name, and a word against the right edge, all in --sub; the letter filled on the card
// PTT goes out on (.card.on .lt)
static void header(int32_t top, ab_card_kind_t k, bool on, const char *name, const char *right)
{
	const ab_font_t *f = &ab_font_r14;
	int32_t base = ab_baseline(f, top, LH14);
	ab_letter(IN_X, top, P(16), P(14), card_letter(k), ab_card_color(k), on);
	ab_text(f, IN_X + P(16) + P(4), base, name, AB_SUB, 0);		// .lt { margin-right: 4px }
	ab_text(f, IN_X + IN_W - ab_text_width(f, right, 0), base, right, AB_SUB, 0);
}

// .sm: 16 squares of 7 px, 3 apart, radius 2; the lit ones green
static void smeter(int32_t top, uint8_t lit)
{
	for (int i = 0; i < 16; i++)
		ab_box(IN_X + P(10) * i, top, P(7), P(7), 2, 0, AB_LN, i < lit ? AB_GREEN : AB_LN, true);
}

// A frequency with its last digits small and dim (.fd { font-size: .62em; margin-left: 1px; color: --sub })
static int32_t freq(int32_t x, int32_t base, const char *main, const char *sub, color_t c)
{
	x = ab_text(&ab_font_r14, x, base, main, c, 0);
	if (sub[0])
		x = ab_text(&ab_font_r14, x + P(1), base, sub, AB_SUB, 0);
	return x;
}

// .env: the envelope, 13 x 10, a 1.5 px stroke (drawn 1 px here), its flap a V to the middle
static void envelope(int32_t x, int32_t base, color_t c)
{
	int ex = (int)((x + 64) >> 7), ey = (int)(base >> 7) - 10;
	gfx_fill(ex, ey, 13, 1, c);
	gfx_fill(ex, ey + 9, 13, 1, c);
	gfx_fill(ex, ey, 1, 10, c);
	gfx_fill(ex + 12, ey, 1, 10, c);
	for (int i = 0; i < 6; i++) {
		gfx_pixel(ex + 1 + i, ey + 1 + i * 4 / 5, c);
		gfx_pixel(ex + 11 - i, ey + 1 + i * 4 / 5, c);
	}
}

// .msgl: "+N " if there are others, the envelope, then the message, green, cut with an ellipsis
static void msg_line(const ab_chan_card_t *c, int32_t base)
{
	const ab_font_t *f = &ab_font_r14;
	int32_t x = IN_X;
	if (c->msg_more) {
		char n[8] = "+";
		n[1] = (char)('0' + (c->msg_more > 9 ? 9 : c->msg_more));
		n[2] = ' ';
		n[3] = 0;
		x = ab_text(f, x, base, n, AB_GREEN, 0);
	}
	envelope(x, base, AB_GREEN);
	x += P(10);					// .env { margin-right: -3px }
	ab_text_fit(f, x, base, " ", AB_GREEN, 0, IN_X + IN_W);
	ab_text_fit(f, x + ab_text_width(f, " ", 0), base, c->msg, AB_GREEN, 0, IN_X + IN_W);
}

// The children of a card, top to bottom: margin-top and height, so the card's own height and the space-between or
// centered distribution can be worked out before anything is drawn
typedef struct {
	int32_t mt[6], h[6];
	int n;
} ab_stack_t;

static int32_t stack_h(const ab_stack_t *s)
{
	int32_t h = P(2) + P(4) + P(6);		// border, padding top and bottom
	for (int i = 0; i < s->n; i++)
		h += s->mt[i] + s->h[i];
	return h;
}

// Each child's top: space-between (the card PTT goes out on) spreads the extra height between the children,
// center puts half of it above them
static void stack_place(const ab_stack_t *s, int32_t card_y, int32_t card_h, bool spread, int32_t *top)
{
	int32_t extra = card_h - stack_h(s), y = card_y + P(1) + P(4);
	if (!spread || s->n < 2)
		y += ab_center(extra);
	for (int i = 0; i < s->n; i++) {
		y += s->mt[i];
		top[i] = y;
		y += s->h[i];
		if (spread && s->n > 1)
			y += extra / (s->n - 1);
	}
}

static void chan_stack(const ab_chan_card_t *c, ab_stack_t *s)
{
	s->n = 0;
	s->mt[s->n] = 0;
	s->h[s->n++] = LH14;					// .hd
	if (c->expanded) {
		s->mt[s->n] = P(2);
		s->h[s->n++] = P(42);				// .big { line-height: 1.05 } at 40 px
		s->mt[s->n] = P(2);
		s->h[s->n++] = LH14;				// .to
		s->mt[s->n] = P(5);				// .tags (spans' line-height 19px) or .msgl (19 px)
		s->h[s->n++] = c->msg[0] ? P(19) : line_box(&ab_font_r14, P(19), c->freq_sub[0] ? &ab_font_r14 : NULL, P(19)).h;
	} else {
		s->mt[s->n] = P(3);				// .ln2, .fd's line-height 1.2 of its own size
		s->h[s->n++] = line_box(&ab_font_r14, LH14, c->freq_sub[0] ? &ab_font_r14 : NULL, LH14).h;
	}
	s->mt[s->n] = c->sweep ? P(7) : P(6);			// .sweep (4 px, the card keeps its height) or .sm
	s->h[s->n++] = c->sweep ? P(6) : P(7);
}

static void chan_draw(const ab_chan_card_t *c, int32_t y, int32_t h)
{
	ab_stack_t s;
	int32_t top[6];
	chan_stack(c, &s);
	stack_place(&s, y, h, c->expanded, top);
	ab_box(CARD_X, y, CARD_W, h, 3, 1, c->expanded ? ab_card_color(c->kind) : AB_LN, AB_SUR, true);
	header(top[0], c->kind, c->expanded, c->list, c->state);
	if (c->expanded) {
		// .big { margin-left: -1px; letter-spacing: -1px }
		// .big { margin: 0 6px 0 -1px; letter-spacing: -1px; text-overflow: ellipsis }
		ab_clip(IN_X - P(1), top[1], IN_W + P(1) - P(6), P(42));
		ab_text_fit(&ab_font_b40, IN_X - P(1), ab_baseline(&ab_font_b40, top[1], P(42)), c->big, AB_TX, -P(1),
			    IN_X + IN_W - P(6));
		gfx_clip_off();
		int32_t base = ab_baseline(&ab_font_r14, top[2], LH14);
		int32_t x = ab_text(&ab_font_r14, IN_X, base, c->to_em, AB_SUB, 0);
		ab_text(&ab_font_r14, x, base, c->to, AB_TX, 0);
		line_t tl = line_box(&ab_font_r14, P(19), c->freq_sub[0] ? &ab_font_r14 : NULL, P(19));
		base = ab_baseline_at(top[3], tl.base);
		if (c->msg[0]) {
			msg_line(c, base);
		} else {
			x = freq(IN_X, base, c->freq, c->freq_sub, AB_TX);
			ab_text(&ab_font_r14, x + P(12), base, c->tag2, AB_TX, 0);	// .tags { gap: 12px }
		}
		smeter(top[4], c->smeter);
	} else {
		line_t ll = line_box(&ab_font_r14, LH14, c->freq_sub[0] ? &ab_font_r14 : NULL, LH14);
		int32_t base = ab_baseline_at(top[1], ll.base);
		if (c->msg[0])
			msg_line(c, base);
		else
			freq(IN_X, base, c->line, c->freq_sub, AB_TX);
		if (c->sweep) {
			// .sweep: 4 px, radius 2, --ln; its segment 22 % wide, violet, sliding (left: 0..78 %)
			ab_box(IN_X, top[2], IN_W, P(4), 2, 0, AB_LN, AB_LN, true);
			ab_box(IN_X + IN_W * c->sweep_pos / 100, top[2], IN_W * 22 / 100, P(4), 2, 0, AB_VIOLET, AB_VIOLET, true);
		} else {
			smeter(top[2], c->smeter);
		}
	}
}

static void team_stack(const ab_home_t *m, ab_stack_t *s)
{
	s->n = 0;
	s->mt[s->n] = 0;
	s->h[s->n++] = LH14;
	for (int i = 0; i < m->team_n && s->n < 6; i++) {
		s->mt[s->n] = i == 0 ? P(2) : 0;
		s->h[s->n++] = LH14;
	}
}

static void team_draw(const ab_home_t *m, int32_t y, int32_t h)
{
	ab_stack_t s;
	int32_t top[6];
	team_stack(m, &s);
	stack_place(&s, y, h, false, top);
	ab_box(CARD_X, y, CARD_W, h, 3, 1, AB_LN, AB_SUR, true);
	header(top[0], AB_CARD_TEAM, false, "Equipe", m->team_note);
	const ab_font_t *f = &ab_font_r14;
	for (int i = 0; i < m->team_n && i + 1 < s.n; i++) {
		int32_t base = ab_baseline(f, top[i + 1], LH14);
		ab_text(f, IN_X, base, m->team[i].name, AB_TX, 0);
		ab_text(f, IN_X + IN_W - ab_text_width(f, m->team[i].where, 0), base, m->team[i].where, AB_TX, 0);
	}
}

// An item's width: "key words [letter]" (.bb b { margin-right: 3px }; .bb .lt { margin: 0 5px 0 3px }) or, for a
// right-hand key, "words key" (.bb .rk b { margin-left: 3px })
static int32_t bar_item_w(const ab_bar_item_t *it)
{
	int32_t w = ab_text_width(&ab_font_r14, it->key, 0) + P(3) + ab_text_width(&ab_font_r14, it->label, 0);
	if (it->card)
		w += ab_text_width(&ab_font_r14, " ", 0) + P(3) + P(15) + P(5);
	return w;
}

// .bb: 24 px at the bottom, a 1 px rule on top, padding 0 5px, items centered, spread with space-between (a lone
// right-hand key against the right edge); when they don't fit they pack from the start and the last one shrinks and
// ends with an ellipsis
void ab_bar(const ab_bar_item_t *items, int n)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_r14;
	int32_t y = SCR_H - BAR_H;
	ab_fill(0, y, P(220), BAR_H, AB_BG);
	ab_fill(0, y, P(220), P(1), AB_LN);
	int32_t top = y + P(1) + ab_center(BAR_H - P(1) - LH14);
	int32_t base = ab_baseline(f, top, LH14);
	int32_t total = 0, x = P(5), gap = 0;
	for (int i = 0; i < n; i++)
		total += bar_item_w(&items[i]);
	if (n == 1 && items[0].rk)
		x = P(215) - total;
	else if (n > 1 && total < P(210))
		gap = (P(210) - total) / (n - 1);
	for (int i = 0; i < n; i++) {
		const ab_bar_item_t *it = &items[i];
		color_t kc = strcmp(it->key, "⌂") == 0 ? AB_GREEN : AB_TX;
		int32_t end = x + bar_item_w(it);
		bool cut = i == n - 1 && end > P(215);
		if (cut)
			ab_clip(x, y, P(215) - x, BAR_H);
		if (it->rk) {
			int32_t k = ab_text(f, x, base, it->label, AB_SUB, 0);
			ab_text(fb, k + P(3), base, it->key, kc, 0);
		} else {
			int32_t k = ab_text(fb, x, base, it->key, kc, 0) + P(3);
			if (cut)
				ab_text_fit(f, k, base, it->label, AB_SUB, 0, P(215));
			else
				k = ab_text(f, k, base, it->label, AB_SUB, 0);
			if (it->card) {
				k = ab_text(f, k, base, " ", AB_SUB, 0);
				ab_card_kind_t c = it->card == 'B' ? AB_CARD_B : it->card == 'S' ? AB_CARD_SCAN : AB_CARD_A;
				ab_letter(k + P(3), top, P(15), P(13), it->card, ab_card_color(c), true);
			}
		}
		if (cut)
			gfx_clip_off();
		x = end + gap;
	}
}

static void bar_draw(const ab_home_t *m)
{
	ab_bar_item_t it[2] = {
		{ m->bar_left_key, m->bar_left, m->bar_left_card, false },
		{ m->bar_right_key, m->bar_right, 0, true },
	};
	ab_bar(it, 2);
}

void ab_home_draw(const ab_home_t *m)
{
	gfx_clear(AB_BG);
	// .scr: a column above the bar (padding-bottom 24px), each card 4px below the last and growing by the same share
	// of what is left (flex: 1 1 auto)
	ab_stack_t sa, sb, se;
	chan_stack(&m->a, &sa);
	int32_t ha = stack_h(&sa), hb = 0, he = 0, n = 1;
	if (m->has_b) {
		chan_stack(&m->b, &sb);
		hb = stack_h(&sb);
		n++;
	}
	if (m->has_team) {
		team_stack(m, &se);
		he = stack_h(&se);
		n++;
	}
	int32_t free = (SCR_H - BAR_H) - (ha + hb + he + P(4) * n), grow = free > 0 ? free / n : 0;
	// Chrome hands out the free space one item at a time, each taking its share of what is left (A 13, then B and the
	// team 13.5 of 40): the first share whole, the rest of it to the others
	int32_t grow_rest = free > 0 && n > 1 ? (free - grow) / (n - 1) : grow;
#ifdef AB_TRACE
	printf("naturals %d %d %d free %d grow %d\n", (int)ha, (int)hb, (int)he, (int)free, (int)grow);
#endif
	int32_t y = P(4);
	chan_draw(&m->a, y, ha + grow);
	y += ha + grow + P(4);
	if (m->has_b) {
		chan_draw(&m->b, y, hb + grow_rest);
		y += hb + grow_rest + P(4);
	}
	if (m->has_team)
		team_draw(m, y, he + grow_rest);
	bar_draw(m);
}
