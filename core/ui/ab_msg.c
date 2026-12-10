// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The Texte app's screens as the simulator draws them (texte, relire, ecrire, msgs) and the discreet screen
// (discret). Lengths in 1/128 px (ab_text.h)
#include <string.h>
#include "ab_msg.h"

#define P(n)		AB_PX(n)
#define LH14		2150		// line-height 1.2 at 14 px
#define LH16		2457		// line-height 1.2 at 16 px
#define LH_HINT		P(17.5)		// .hint: line-height 1.25

static color_t card_color(char c)
{
	return c == 'B' ? AB_AMBER : AB_BLUE;
}

// A glyph the fonts lack, drawn: › (a chevron, about the 16 px bold glyph's ink) with its left at x
static void chevron(int32_t x, int32_t base, color_t c)
{
	int px = (int)((x + 64) / 128), py = (int)((base + 64) / 128) - 11;
	for (int i = 0; i < 5; i++) {
		gfx_fill(px + i, py + i, 2, 1, c);
		gfx_fill(px + i, py + 8 - i, 2, 1, c);
	}
}

// ↙ (received) or ↗ (sent), the 16 px bold arrows, in an 18 x 16 box at x, top
static void arrow(int32_t x, int32_t top, bool in, color_t c)
{
	// ↙ as the simulator's 16 px bold glyph draws it, 7 x 7: a short shaft from the top right into a 5 x 4 head at the
	// bottom left; ↗ is the same turned half a turn
	static const uint8_t from[7] = { 5, 4, 3, 0, 0, 0, 0 }, to[7] = { 6, 6, 5, 5, 4, 4, 4 };
	int px = (int)((x + 64) / 128) + 5, py = (int)((top + 64) / 128) + 6;
	for (int r = 0; r < 7; r++) {
		if (in)
			gfx_fill(px + from[r], py + r, to[r] - from[r] + 1, 1, c);
		else
			gfx_fill(px + 6 - to[r], py + 6 - r, to[r] - from[r] + 1, 1, c);
	}
}

// .dest at y (its top): "Pour", the card's letter outlined, the name cut where the right part starts; ◎ against the
// right edge, or the count (16 px bold)
static void dest(int32_t y, const ab_dest_t *d)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	int32_t top = y + P(3), base = ab_baseline(f, top, LH14);
	ab_text(f, P(6), base, "Pour ", AB_TX, 0);
	ab_letter(P(45.609), top, P(16), P(14), d->card, card_color(d->card), false);
	const char *r = d->count[0] ? d->count : "◎";
	int32_t rw = ab_text_width(fb, r, 0), rx = P(214) - rw;
	ab_text(fb, rx, ab_baseline(fb, top + P(0.391), P(16)), r, AB_SUB, 0);
	ab_clip(P(67.609), y, rx - P(6) - P(67.609), P(22.797));
	ab_text_fit(f, P(67.609), base, d->name, AB_TX, 0, rx - P(6));
	gfx_clip_off();
}

// The bytes of the next UTF-8 character at s
static int u8len(const char *s)
{
	unsigned char c = (unsigned char)*s;
	return c < 0x80 ? 1 : c < 0xE0 ? 2 : c < 0xF0 ? 3 : 4;
}

// .box with a message: 1 px --ln border, radius 3, --sur, padding 5px 7px, its text broken anywhere (word-break:
// break-all), then the cursor (its color; 0: none) right after it
static void box(int32_t y, int32_t h, const char *text, color_t cursor)
{
	const ab_font_t *f = &ab_font_r14;
	ab_box(P(4), y, P(212), h, 3, 1, AB_LN, AB_SUR, true);
	int32_t x0 = P(12), right = P(208), x = x0, top = y + P(6);
	char ch[5];
	for (const char *s = text; *s;) {
		int n = u8len(s);
		memcpy(ch, s, (size_t)n);
		ch[n] = '\0';
		s += n;
		int32_t w = ab_text_width(f, ch, 0);
		if (x + w > right && x > x0) {
			x = x0;
			top += LH14;
		}
		if (top + LH14 > y + h)
			return;
		x = ab_text(f, x, ab_baseline(f, top, LH14), ch, AB_TX, 0);
	}
	if (cursor) {
		if (x + ab_text_width(f, "|", 0) > right) {
			x = x0;
			top += LH14;
		}
		ab_text(f, x, ab_baseline(f, top, LH14), "|", cursor, 0);
	}
}

// .lr (LR in the simulator): ab_row's row with its padding of 6 px (.row has 5): the label 16 px bold, no value
static void lr_row(int32_t y, int32_t h, const char *label, bool sel, ab_ctx_t ctx, bool last)
{
	const ab_font_t *fb = &ab_font_b16;
	int32_t inner = h - (last ? 0 : P(1));
	if (sel)
		ab_box(0, y, P(220), inner, 3, 1, ab_sel_frame(ctx), ab_sel_fill(ctx), true);
	if (!last)
		ab_fill(0, y + h - P(1), P(220), P(1), AB_LN);
	ab_text(fb, P(6), ab_baseline(fb, y + ab_center(inner - P(19)), P(19)), label, AB_TX, 0);
}

void ab_texte_draw(const ab_texte_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	gfx_clear(AB_BG);
	dest(P(6), &m->d);
	ab_text(f, P(5), ab_baseline(f, P(34.797), LH14), "Quoi ?", AB_TX, 0);
	int32_t top[5], h[5];
	ab_rows(5, P(53.594), P(286), P(34), top, h);
	ab_ctx_t ctx = m->d.card == 'B' ? AB_CTX_B : AB_CTX_A;
	for (int i = 0; i < 5; i++) {
		const char *label = i < AB_QUICK_N ? m->quick[i] : "Ecrire un message ";
		lr_row(top[i], h[i], label, i == m->sel, ctx, i == 4);
		if (i == 4)
			chevron(P(6) + ab_text_width(fb, label, 0) + P(1),
				ab_baseline(fb, top[i] + ab_center(h[i] - P(19)), P(19)), AB_TX);
	}
	ab_bar_item_t ok = { "OK", "Ecrire", 0, false }, rx = { "#", "Reçus", 0, false };
	ab_bar_item_t it[2] = { ok, rx };
	if (m->sel == 4)
		ab_bar(it, 2);
	else
		ab_bar(&it[1], 1);
}

void ab_relire_draw(const ab_relire_t *m)
{
	const ab_font_t *f = &ab_font_r14;
	gfx_clear(AB_BG);
	ab_title("RELIRE");
	dest(P(24), &m->d);
	box(P(54.797), P(155.203), m->text, 0);
	// .pttb: 64 px, 1 px red border, radius 3, "PTT pour envoyer" centered (.6ch between the key and its words)
	ab_box(P(4), P(216), P(212), P(64), 3, 1, AB_RED, AB_BG, false);
	int32_t kw = ab_text_width(f, m->send_key, 0), gap = ab_text_width(f, "0", 0) * 6 / 10;
	int32_t w = kw + gap + ab_text_width(f, "pour envoyer", 0);
	int32_t x = P(4) + ab_center(P(212) - w), base = ab_baseline(f, P(216) + ab_center(P(64) - LH14), LH14);
	ab_text(f, x, base, m->send_key, AB_RED, 0);
	ab_text(f, x + kw + gap, base, "pour envoyer", AB_TX, 0);
	ab_bar_item_t it[2] = { { m->send_key, "Envoyer", 0, false }, { "⌂", "Annuler", 0, true } };
	ab_bar(it, 2);
}

void ab_ecrire_draw(const ab_ecrire_t *m)
{
	const ab_font_t *f = &ab_font_r14;
	gfx_clear(AB_BG);
	ab_title("ECRIRE");
	dest(P(24), &m->d);
	box(P(54.797), P(172.703), m->text, card_color(m->d.card));
	// .hint .kp: the keys' letters, three columns spread (space-between), 17.5 px lines
	static const char *const kp[9] = { "2 ABC", "3 DEF", "4 GHI", "5 JKL", "6 MNO", "7 PQRS", "8 TUV", "9 WXYZ",
					   "0 espace" };
	int32_t cw[3] = { 0, 0, 0 };
	for (int i = 0; i < 9; i++) {
		int32_t w = ab_text_width(f, kp[i], 0);
		if (w > cw[i % 3])
			cw[i % 3] = w;
	}
	int32_t gap = (P(210) - cw[0] - cw[1] - cw[2]) / 2;
	for (int i = 0; i < 9; i++) {
		int c = i % 3;
		int32_t x = P(5) + (c > 0 ? cw[0] + gap : 0) + (c > 1 ? cw[1] + gap : 0);
		ab_text(f, x, ab_baseline(f, P(230.5) + (i / 3) * LH_HINT, LH_HINT), kp[i], AB_SUB, 0);
	}
	ab_bar_item_t it[1] = { { m->del_key, "Effacer", 0, false } };
	ab_bar(it, 1);
}

void ab_msgs_draw(const ab_msgs_t *m)
{
	const ab_font_t *f = &ab_font_r14;
	gfx_clear(AB_BG);
	ab_title("MESSAGES");
	ab_sub(P(24), "Reçus et envoyés", 0, "");
	if (m->n == 0) {
		const char *s = "Aucun message";
		ab_text(f, ab_center(P(220) - ab_text_width(f, s, 0)), ab_baseline(f, P(157.25), LH_HINT), s, AB_SUB, 0);
	}
	// .msg: the rows share 46..286 equally, a 1 px rule under each but the last; the arrow in an 18 px column, centered,
	// then two lines centered together: the name (cut with an ellipsis) and the age against the right edge, and under
	// them the text, cut with an ellipsis
	// each row its 1 px rule (the last none) in an equal share: 240 px + the rule the last doesn't have
	int32_t step = m->n ? (P(240) + P(1)) / m->n : 0;
	for (int i = 0; i < m->n; i++) {
		const ab_msg_row_t *r = &m->row[i];
		bool last = i == m->n - 1;
		int32_t y = P(46) + i * step, h = step, inner = h - P(1);
		if (i == m->sel)
			ab_box(0, y, P(220), inner, 3, 1, ab_sel_frame(AB_CTX_APPS), ab_sel_fill(AB_CTX_APPS), true);
		if (!last)
			ab_fill(0, y + h - P(1), P(220), P(1), AB_LN);
		arrow(P(6), y + ab_center(inner - P(16)), r->in, r->in ? AB_GREEN : AB_SUB);
		int32_t lt = y + ab_center(inner - 2 * LH14 - P(2)), base = ab_baseline(f, lt, LH14);	// two lines, 2 px between (.mb p)
		int32_t aw = ab_text_width(f, r->age, 0);
		ab_text(f, P(214) - aw, base, r->age, AB_SUB, 0);
		int32_t nx = P(30);
		if (r->card) {
			// the card the message came in on: its letter outlined (.lt, 16 px, 6 px in), then " · " and the name
			ab_letter(P(36), lt, P(16), LH14, r->card, card_color(r->card), false);
			nx = ab_text(f, P(56), base, " · ", AB_TX, 0);
		}
		ab_text_fit(f, nx, base, r->name, AB_TX, 0, P(214) - aw - P(6));
		ab_text_fit(f, P(30), ab_baseline(f, lt + LH14 + P(2), LH14), r->text, r->in ? AB_TX : AB_SUB, 0, P(214));
	}
	ab_bar_item_t it[2] = { { m->del_key, "Effacer", 0, false }, { "⌂", "Retour", 0, true } };
	ab_bar(it, 2);
}

// A line of the discreet screen centered at top: words, the card's letter outlined (16 px, 4 px after it), words
static void disc_line(int32_t top, const ab_disc_line_t *l)
{
	const ab_font_t *f = &ab_font_r14;
	int32_t w = ab_text_width(f, l->pre, 0) + (l->card ? P(20) : 0) + ab_text_width(f, l->post, 0);
	int32_t x = ab_center(P(220) - w), base = ab_baseline(f, top, LH14);
	x = ab_text(f, x, base, l->pre, AB_DIM, 0);
	if (l->card) {
		ab_letter(x, top, P(16), P(14), l->card, card_color(l->card), false);
		x += P(20);
	}
	ab_text(f, x, base, l->post, AB_DIM, 0);
}

void ab_discret_draw(const ab_discret_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	gfx_clear(AB_BG);
	// .disc: a column centered above the bar, 6 px between its lines, everything --dim
	int32_t top = ab_center(P(286) - (LH16 + 4 * LH14 + 4 * P(6)));
	ab_text(fb, ab_center(P(220) - ab_text_width(fb, "Discret", 0)), ab_baseline(fb, top, LH16), "Discret", AB_DIM, 0);
	top += LH16 + P(6);
	disc_line(top, &m->ptt);
	top += LH14 + P(6);
	disc_line(top, &m->watch);
	static const char *const tail[2] = { "Ecran, bips, LED coupés", "Rien d'autre ne change" };
	for (int i = 0; i < 2; i++) {
		top += LH14 + P(6);
		ab_text(f, ab_center(P(220) - ab_text_width(f, tail[i], 0)), ab_baseline(f, top, LH14), tail[i], AB_DIM, 0);
	}
	ab_bar_item_t it[1] = { { "⌂", "Maintenir : sortir", 0, true } };
	ab_bar(it, 1);
}
