// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The Texte app's screens as the simulator draws them (texte, relire, ecrire, msgs) and the discreet screen
// (discret). Lengths in 1/128 px (ab_text.h)
#include <string.h>
#include "ab_ident.h"
#include "ab_msg.h"

#define P(n)		AB_PX(n)
#define LH14		2150		// line-height 1.2 at 14 px
#define LH16		2457		// line-height 1.2 at 16 px
#define LH_HINT		P(17.5)		// .hint: line-height 1.25

static color_t card_color(char c)
{
	return c == 'B' ? AB_AMBER : AB_BLUE;
}

#define CURSOR_AB	((color_t)1)	// box()'s cursor in both cards' colors (no theme color is this dark blue)

// A glyph the fonts lack, drawn: › (a chevron, about the 16 px bold glyph's ink) with its left at x
static void chevron(int32_t x, int32_t base, color_t c)
{
	int px = (int)((x + 64) / 128), py = (int)((base + 64) / 128) - 11;
	for (int i = 0; i < 5; i++) {
		gfx_fill(px + i, py + i, 2, 1, c);
		gfx_fill(px + i, py + 8 - i, 2, 1, c);
	}
}

// A card's letter w wide (.lt shrunk by the .dest flex line: 16 px, down to its border and its letter): the box as
// ab_letter draws it, its two halves, the letter centered in it
static void letter_w(int32_t x, int32_t line_top, int32_t w, char c, color_t col)
{
	const ab_font_t *f = &ab_font_r14;
	if (w >= P(16)) {
		ab_letter(x, line_top, c, col);
		return;
	}
	int32_t half = w / 2;
	ab_clip(x, line_top - P(4), half, P(26));
	ab_letter(x, line_top, ' ', col);
	ab_clip(x + half, line_top - P(4), w - half, P(26));
	ab_letter(x + w - P(16), line_top, ' ', col);
	gfx_clip_off();
	char t[2] = { c, 0 };
	ab_text(f, x + P(1) + ab_center(w - P(2) - (int32_t)(f->adv / 32)), ab_baseline(f, line_top, LH14), t,
		AB_BFG, 0);
}

// .dest at y (its top), pad its top padding (3, 8 over a .box: .dest:has(+.box)): a flex line 208 wide from x 6, its
// items 6 apart: "Pour", the card's letter (both, A then B, for 'X'), the name, and ◎ or the count (16 px bold)
// against the right edge. Too long, the letters and the name shrink as flex-shrink shares it out (by their widths,
// the letters no narrower than their border and letter, the name down to nothing, cut with an ellipsis)
static void dest(int32_t y, int32_t pad, const ab_dest_t *d)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	int32_t top = y + pad, base = ab_baseline(f, top, LH14);
	const char *r = d->count[0] ? d->count : "◎";
	int nl = d->card == 'X' ? 2 : 1;
	int32_t wp = ab_text_width(f, "Pour", 0), rw = ab_text_width(fb, r, 0);
	int32_t w[3] = { P(16), P(16), ab_text_width(f, d->name, 0) };	// the letters, the name
	int32_t lo[3] = { P(2) + (int32_t)(f->adv / 32), P(2) + (int32_t)(f->adv / 32), 0 };
	bool on[3] = { true, nl == 2, true };
	int32_t over = wp + nl * P(16) + w[2] + rw + (nl + 2) * P(6) - P(208);
	while (over > 0) {
		int32_t sum = 0;
		for (int i = 0; i < 3; i++)
			if (on[i] && w[i] > lo[i])
				sum += w[i];
		if (sum == 0)
			break;
		bool clamped = false;
		for (int i = 0; i < 3; i++)
			if (on[i] && w[i] > lo[i] && w[i] - (int32_t)((int64_t)over * w[i] / sum) < lo[i]) {
				over -= w[i] - lo[i];
				w[i] = lo[i];
				clamped = true;
			}
		if (clamped)
			continue;
		int32_t taken = 0;
		for (int i = 0; i < 3; i++)
			if (on[i] && w[i] > lo[i]) {
				int32_t k = (int32_t)((int64_t)over * w[i] / sum);
				w[i] -= k;
				taken += k;
			}
		over -= taken;
		if (taken == 0)
			break;
	}
	ab_text(f, P(6), base, "Pour", AB_TX, 0);
	// a flex item here (not inline): centered in the line, 0.4 px below its top, so a pixel lower than in a line of
	// text
	int32_t x = P(6) + wp + P(6);
	if (nl == 2) {
		letter_w(x, top + AB_LT_RISE, w[0], 'A', AB_BLUE);
		x += w[0] + P(6);
		letter_w(x, top + AB_LT_RISE, w[1], 'B', AB_AMBER);
		x += w[1] + P(6);
	} else {
		letter_w(x, top + AB_LT_RISE, w[0], d->card, card_color(d->card));
		x += w[0] + P(6);
	}
	int32_t rx = P(214) - rw;
	ab_text(fb, rx, ab_baseline(fb, top + P(0.391), P(16)), r, AB_SUB, 0);
	int32_t right = x + w[2] < rx - P(6) ? x + w[2] : rx - P(6);
	if (right > x) {
		ab_clip(x, y, right - x, pad + P(19.797));
		ab_text_fit(f, x, base, d->name, AB_TX, 0, right);
		gfx_clip_off();
	}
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
		int32_t cw = ab_text_width(f, "|", 0);
		if (x + cw > right) {
			x = x0;
			top += LH14;
		}
		int32_t base = ab_baseline(f, top, LH14);
		if (cursor == CURSOR_AB) {
			// .abt: an <i>, so the bar slanted as the browser slants a font without italics (about 12 degrees,
			// about its baseline), in both cards' colors: blue on the left half of its box, amber on the right
			float split = (x + cw / 2) / 128.0f, ux = x / 128.0f + 4.4f;
			int b = (int)(base >> 7);
			for (int r = b - 12; r <= b + 1; r++) {
				float cx = ux + 0.215f * (float)(b - 1 - r);
				for (int px = (int)cx - 2; px <= (int)cx + 2; px++) {
					// coverage of the pixel by a bar 1.4 px wide centered on cx, in 16ths
					float lo = cx - 0.7f > px ? cx - 0.7f : (float)px, hi = cx + 0.7f < px + 1 ? cx + 0.7f : px + 1.0f;
					if (hi <= lo)
						continue;
					unsigned a16 = (unsigned)((hi - lo) * 16.0f + 0.5f);
					if (r == b + 1)
						a16 /= 2;	// the bar's foot ends inside that row
					ab_px_blend(px, r, px + 0.5f < split ? AB_BLUE : AB_AMBER, a16);
				}
			}
		} else {
			ab_text(f, x, base, "|", cursor, 0);
		}
	}
}

// .lr (LR in the simulator): ab_row's row with its padding of 6 px (.row has 5): the label 16 px bold, no value.
// both: selected for both cards (.absel), its frame blue on the left half, amber on the right
static void lr_row(int32_t y, int32_t h, const char *label, bool sel, ab_ctx_t ctx, bool last, bool both)
{
	const ab_font_t *fb = &ab_font_b16;
	bool ab = sel && both;	// its 1 px border takes the rule's place: the whole row high
	int32_t inner = h - (last || ab ? 0 : P(1));
	if (ab) {
		ab_box(0, y, P(220), inner, 3, 1, AB_BLUE, AB_FOCUS, true);
		ab_clip(P(110), y, P(110), inner);
		ab_box(0, y, P(220), inner, 3, 1, AB_AMBER, AB_FOCUS, true);
		gfx_clip_off();
	} else if (sel) {
		ab_box(0, y, P(220), inner, 3, 1, ab_sel_frame(ctx), ab_sel_fill(ctx), true);
	}
	if (!last && !ab)
		ab_fill(0, y + h - P(1), P(220), P(1), AB_LN);
	ab_text(fb, ab ? P(7) : P(6), ab_baseline(fb, y + ab_center(inner - P(19)), P(19)), label, AB_TX, 0);
}

void ab_texte_draw(const ab_texte_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	gfx_clear(AB_BG);
	dest(P(6), P(3), &m->d);
	ab_text(f, P(5), ab_baseline(f, P(34.797), LH14), "Quoi ?", AB_TX, 0);
	int32_t top[5], h[5];
	ab_rows(5, P(53.594), P(286), P(34), top, h);
	ab_ctx_t ctx = m->d.card == 'B' ? AB_CTX_B : AB_CTX_A;
	for (int i = 0; i < 5; i++) {
		const char *label = i < AB_QUICK_N ? m->quick[i] : "Ecrire un message ";
		lr_row(top[i], h[i], label, i == m->sel, ctx, i == 4, m->d.card == 'X');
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
	dest(P(24), P(8), &m->d);
	box(P(56.797), P(153.203), m->text, 0);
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
	dest(P(24), P(8), &m->d);
	box(P(56.797), P(170.704), m->text, m->d.card == 'X' ? CURSOR_AB : card_color(m->d.card));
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

// .bub: a message as a chat bubble, 78 % of the 204 px between the side paddings, received ones on the left (--sur,
// --ln border), sent ones on the right (the blue at 20 % over the background, its border at 45 %); radius 4 with the
// corner on the tail's side square; padding 6px 8px. Its header: who (received), "À " and who (sent), the card's letter
// first when known, in --sub, cut with an ellipsis 8 px before the age against the right; under it (1 px) the text,
// cut with an ellipsis. Selected: a green border and a 1 px green ring outside it. Returns its height
static int32_t bubble(int32_t y, const ab_msg_row_t *r, bool sel)
{
	const ab_font_t *f = &ab_font_r14;
	const int32_t w = P(159.109);		// 78 % of 204 px, to Chrome's layout unit
	int32_t x = r->in ? P(8) : P(212) - w;
	// the header's line holds the card's letter: a pixel taller, its text a pixel lower; the age's span stays at the top
	int32_t hh = LH14 + (r->card ? AB_LT_RISE : 0), h = P(2) + P(12) + hh + P(1) + LH14;
	uint8_t sq = r->in ? AB_BL : AB_BR, corners = (uint8_t)(AB_CORNERS & ~sq);
	color_t fill = r->in ? AB_SUR : ab_mix(AB_BLUE, AB_BG, 20);
	color_t border = sel ? AB_GREEN : r->in ? AB_LN : ab_mix(AB_BLUE, AB_BG, 45);
	if (sel)
		ab_box_c(x - P(1), y - P(1), w + P(2), h + P(2), 5, 0, AB_GREEN, AB_GREEN, true, corners);
	ab_box_c(x, y, w, h, 4, 1, border, fill, true, corners);
	int32_t ix = x + P(9), iw = w - P(18), top = y + P(7);
	int32_t aw = ab_text_width(f, r->age, 0);
	ab_text(f, ix + iw - aw, ab_baseline(f, top, LH14), r->age, AB_SUB, 0);
	int32_t lt = top + (r->card ? AB_LT_RISE : 0), base = ab_baseline(f, lt, LH14), right = ix + iw - aw - P(8);
	ab_clip(ix, y, right - ix, h);
	int32_t nx = ix;
	if (!r->in)
		nx = ab_text(f, nx, base, "À ", AB_SUB, 0);
	if (r->card) {
		ab_letter(nx, lt, r->card, card_color(r->card));
		nx = ab_text(f, nx + P(16) + P(4), base, " · ", AB_SUB, 0);		// .lt { margin-right: 4px }
	}
	ab_text_fit(f, nx, base, r->name, AB_SUB, 0, right);
	gfx_clip_off();
	int32_t pt = top + hh + P(1);
	ab_clip(ix, pt, iw, LH14);
	ab_text_fit(f, ix, ab_baseline(f, pt, LH14), r->text, AB_TX, 0, ix + iw);
	gfx_clip_off();
	return h;
}

void ab_msgs_draw(const ab_msgs_t *m)
{
	const ab_font_t *f = &ab_font_r14;
	gfx_clear(AB_BG);
	ab_title("MESSAGES");
	ab_sub(P(24), "Reçus", 0, "Envoyés");
	if (m->n == 0) {
		const char *s = "Aucun message";
		ab_text(f, ab_center(P(220) - ab_text_width(f, s, 0)), ab_baseline(f, P(157.25), LH_HINT), s, AB_SUB, 0);
	}
	// .msgs.bubs: the bubbles from 54 px (padding-top 8), 12 px apart, as many as the screen shows (four)
	int32_t y = P(54);
	for (int i = 0; i < m->n; i++)
		y += bubble(y, &m->row[i], i == m->sel) + P(12);
	ab_bar_item_t it[2] = { { m->del_key, "Effacer", 0, false }, { "⌂", "Retour", 0, true } };
	ab_bar(it, 2);
}

// A line of the discreet screen centered at top: words, the card's letter (16 px, 4 px after it), words. A line
// holding the letter is a pixel taller, its text a pixel lower; returns the line's height
static int32_t disc_line(int32_t top, const ab_disc_line_t *l)
{
	const ab_font_t *f = &ab_font_r14;
	if (l->card)
		top += AB_LT_RISE;
	int32_t w = ab_text_width(f, l->pre, 0) + (l->card ? P(20) : 0) + ab_text_width(f, l->post, 0);
	int32_t x = ab_center(P(220) - w), base = ab_baseline(f, top, LH14);
	x = ab_text(f, x, base, l->pre, AB_DIM, 0);
	if (l->card) {
		ab_letter(x, top, l->card, card_color(l->card));
		x += P(20);
	}
	ab_text(f, x, base, l->post, AB_DIM, 0);
	return LH14 + (l->card ? AB_LT_RISE : 0);
}

void ab_discret_draw(const ab_discret_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	gfx_clear(AB_BG);
	// .disc: a column centered above the bar, 6 px between its lines, everything --dim
	int32_t rise = (m->ptt.card ? AB_LT_RISE : 0) + (m->watch.card ? AB_LT_RISE : 0);
	int32_t top = ab_center(P(286) - (LH16 + 4 * LH14 + rise + 4 * P(6)));
	ab_text(fb, ab_center(P(220) - ab_text_width(fb, "Discret", 0)), ab_baseline(fb, top, LH16), "Discret", AB_DIM, 0);
	top += LH16 + P(6);
	top += disc_line(top, &m->ptt) + P(6);
	top += disc_line(top, &m->watch);
	const char *const tail[2] = { "Ecran éteint", m->pos ? "Position : envoyée au PC" : "Rien d'autre ne change" };
	for (int i = 0; i < 2; i++) {
		top += (i ? LH14 : 0) + P(6);
		ab_text(f, ab_center(P(220) - ab_text_width(f, tail[i], 0)), ab_baseline(f, top, LH14), tail[i], AB_DIM, 0);
	}
	ab_bar_item_t it[1] = { { "⌂", "Maintenir : sortir", 0, true } };
	ab_bar(it, 1);
}
