// SPDX-License-Identifier: MIT
// Copyright (c) 2026 Après le bip
// The Réglages app and its pages (ab_set.h), laid out as the simulator's CSS lays them out (reglages(), squelch(),
// energie(), info(), affichage(), touches(), langue(), discretc()). Lengths in 1/128 px (ab_text.h). The previews of
// the themes (.ths) and of discreet mode (.dp) are drawn with the 14 px font and plain shapes: the simulator draws
// them smaller (10 to 13 px), with a few glyphs the fonts don't have (●, ○, ♪, the frequency's small digits)
#include <string.h>
#include "ab_set.h"

#define P(n)		AB_PX(n)
#define LH14		2150		// line-height 1.2 at 14 px, as Chrome holds it
#define LH16		P(19)		// a row's name: 16 px bold, line-height 19px
#define HINT_LH		P(17.5)		// .hint: line-height 1.25

// a % of fg over bg, per 8-bit channel
static color_t mixp(color_t fg, color_t bg, unsigned pct)
{
	unsigned fr = (fg >> 11) * 255u / 31u, fgg = ((fg >> 5) & 63u) * 255u / 63u, fb = (fg & 31u) * 255u / 31u;
	unsigned br = (bg >> 11) * 255u / 31u, bgg = ((bg >> 5) & 63u) * 255u / 63u, bb = (bg & 31u) * 255u / 31u;
	return RGB565((fr * pct + br * (100u - pct) + 50u) / 100u, (fgg * pct + bgg * (100u - pct) + 50u) / 100u,
		      (fb * pct + bb * (100u - pct) + 50u) / 100u);
}

// .vl: opacity .45 over the background
static color_t fade(color_t c, bool dim)
{
	return dim ? mixp(c, AB_BG, 45) : c;
}

// Text wrapped at its spaces to room (and at '\n'), a line every lh from top; the lines it takes. draw false: only
// counts them
static int wrap(const ab_font_t *f, int32_t x, int32_t top, int32_t lh, int32_t room, const char *s, color_t fg,
		bool draw)
{
	char line[AB_INFO_MAX], cand[AB_INFO_MAX];
	int n = 0;
	line[0] = '\0';
	while (*s) {
		// the next word and what ends it
		size_t w = strcspn(s, " \n");
		char end = s[w];
		strcpy(cand, line);
		if (cand[0] && strlen(cand) + 1 + w < sizeof cand)
			strcat(cand, " ");
		if (strlen(cand) + w < sizeof cand)
			strncat(cand, s, w);
		if (line[0] && ab_text_width(f, cand, 0) > room) {
			if (draw)
				ab_text(f, x, ab_baseline(f, top + n * lh, lh), line, fg, 0);
			n++;
			line[0] = '\0';
			if (w < sizeof line)
				strncat(line, s, w);
		} else {
			strcpy(line, cand);
		}
		s += w;
		if (end == '\n') {
			if (draw)
				ab_text(f, x, ab_baseline(f, top + n * lh, lh), line, fg, 0);
			n++;
			line[0] = '\0';
		}
		if (*s)
			s++;
	}
	if (line[0]) {
		if (draw)
			ab_text(f, x, ab_baseline(f, top + n * lh, lh), line, fg, 0);
		n++;
	}
	return n;
}

// .hint: padding 3px 5px, its lines 17.5 px apart, in --sub
static void hint(int32_t box_top, int32_t x, int32_t room, const char *s)
{
	(void)wrap(&ab_font_r14, x, box_top + P(3), HINT_LH, room, s, AB_SUB, true);
}

// "›" (not in the fonts): a chevron in its place, a 14 px character before right
static void chevron(int32_t right, int32_t mid, color_t c)
{
	int cx = (int)((right - P(3.2)) >> 7), cy = (int)(mid >> 7) + 1;
	for (int d = 0; d < 4; d++) {
		gfx_pixel(cx - 2 + d, cy - 3 + d, c);
		gfx_pixel(cx - 1 + d, cy - 3 + d, c);
		gfx_pixel(cx - 2 + d, cy + 3 - d, c);
		gfx_pixel(cx - 1 + d, cy + 3 - d, c);
	}
}

// .lr: its name 16 px bold from the left (after lx more, a checkbox's room), a value 14 px against the right (--sub,
// the text color when selected), a rule under it but the last; selected: the apps' fill and frame
static void lr(int32_t x, int32_t y, int32_t w, int32_t h, int32_t lx, const char *label, const char *right, bool sel,
	       bool last)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	int32_t inner = h - (last ? 0 : P(1));
	if (sel)
		ab_box(x, y, w, inner, 3, 1, ab_sel_frame(AB_CTX_APPS), ab_sel_fill(AB_CTX_APPS), true);
	if (!last)
		ab_fill(x, y + h - P(1), w, P(1), AB_LN);
	// a quarter pixel left of the padding: where Chrome's glyphs land (measured against the simulator)
	ab_text(fb, x + P(6) + lx - P(0.25), ab_baseline(fb, y + ab_center(inner - LH16), LH16), label, AB_TX, 0);
	if (right == NULL || !right[0])
		return;
	color_t c = sel ? AB_TX : AB_SUB;
	int32_t top = y + ab_center(inner - LH14);
	if (strcmp(right, "›") == 0)
		chevron(x + w - P(6), top + LH14 / 2, c);
	else
		ab_text(f, x + w - P(6) - ab_text_width(f, right, 0), ab_baseline(f, top, LH14), right, c, 0);
}

// .seg: n bars 10 px high, 3 px apart, from 5 to 215 px; the first on of them green
static void seg(int32_t y, int n, int on, bool dim)
{
	int32_t gap = P(3), w = (P(210) - gap * (n - 1)) / n;
	for (int i = 0; i < n; i++)
		ab_box(P(5) + i * (w + gap), y + P(3), w, P(10), 2, 0, AB_BG, fade(i < on ? AB_GREEN : AB_LN, dim), true);
}

// .sub2: 22 px, a rule under it, words in --sub on the left and right (faded with its section)
static void sub2(int32_t y, const char *left, const char *right, bool dim)
{
	const ab_font_t *f = &ab_font_r14;
	ab_fill(0, y + P(21), P(220), P(1), fade(AB_LN, dim));
	int32_t base = ab_baseline(f, y + ab_center(P(21) - LH14), LH14);
	ab_text(f, P(5), base, left, fade(AB_SUB, dim), 0);
	ab_text(f, P(215) - ab_text_width(f, right, 0), base, right, fade(AB_SUB, dim), 0);
}

// Rows sharing y0..y1 with no upper bound (.scr>.lr here: max-height none), a 1 px rule under each but the last
static void rows(int n, int32_t y0, int32_t y1, int32_t min_h, int32_t *top, int32_t *h)
{
	int32_t natural = n * min_h + (n - 1) * P(1);
	int32_t share = y1 - y0 > natural ? (y1 - y0 - natural) / n : 0;
	for (int i = 0; i < n; i++) {
		top[i] = y0;
		h[i] = min_h + (i < n - 1 ? P(1) : 0) + share;
		y0 += h[i];
	}
}

static void bar_back(const char *label)
{
	ab_bar_item_t it[1] = { { "⌂", label, 0, true } };
	ab_bar(it, 1);
}

static void text_c(const ab_font_t *f, int32_t cx, int32_t top, const char *s, color_t c)
{
	ab_text(f, cx - ab_text_width(f, s, 0) / 2, ab_baseline(f, top, LH14), s, c, 0);
}

// --- Réglages ---

void ab_reglages_draw(const ab_reglages_t *m)
{
	static const char *const name[AB_REGLAGES_ROWS] = { "Squelch général", "Mode discret", "Affichage", "Energie",
							   "Touches", "Identité", "Langue" };
	static const char *const help[AB_REGLAGES_ROWS] = { "Coupe le souffle, 0 à 9", "Ecran, bips, LED coupés",
							   "Thème, rétroéclairage", "Economie, batterie",
							   "Fonction de SK1 et SK2", "Nom et ID de la radio",
							   "Langue des écrans" };
	gfx_clear(AB_BG);
	ab_title("REGLAGES");
	// the rows share 24 .. 262.5 px (34 px at least, the hint's line under them)
	int32_t y0 = P(24), y1 = P(262.5);
	// the last row (no rule) 34 px, the others an equal share of the rest
	int32_t span = y1 - y0 - P(34);
	for (int i = 0; i < AB_REGLAGES_ROWS; i++) {
		int32_t t = y0 + span * i / (AB_REGLAGES_ROWS - 1);
		int32_t b = i == AB_REGLAGES_ROWS - 1 ? y1 : y0 + span * (i + 1) / (AB_REGLAGES_ROWS - 1);
		lr(0, t, P(220), b - t, 0, name[i], m->value[i], i == m->sel, i == AB_REGLAGES_ROWS - 1);
	}
	hint(y1, P(5), P(210), help[m->sel < AB_REGLAGES_ROWS ? m->sel : 0]);
	bar_back("Retour");
}

// --- Squelch général ---

void ab_squelch_draw(const ab_squelch_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fd = &ab_font_b40;
	gfx_clear(AB_BG);
	ab_title("SQUELCH GENERAL");
	hint(P(60.859), P(10), P(200), "Coupe le souffle quand personne ne parle. Plus haut : seuls les signaux forts "
				       "s'entendent.");
	// .dig.c: 40 px bold, letter-spacing -1px, centered, padding-top 4px
	char d[4] = { (char)('0' + (m->level > 9 ? 9 : m->level)), 0 };
	ab_text(fd, ab_center(P(220) - ab_text_width(fd, d, -P(1))), ab_baseline(fd, P(164.359), P(48)), d, AB_TX, -P(1));
	seg(P(212.359), 10, m->level, false);
	// .axis: padding 2px 5px
	int32_t base = ab_baseline(f, P(230.359), LH14);
	ab_text(f, P(5), base, "Tout passe", AB_SUB, 0);
	ab_text(f, P(215) - ab_text_width(f, "Forts", 0), base, "Forts", AB_SUB, 0);
	ab_bar(NULL, 0);	// "OK Valider" isn't shown: OK always validates
}

// --- Energie ---

void ab_energie_draw(const ab_energie_t *m)
{
	const ab_font_t *f = &ab_font_r14, *fb = &ab_font_b16;
	gfx_clear(AB_BG);
	ab_title("ENERGIE");
	// .enb: the battery (.bat3, 26 x 52, 1 px --sub border, padding 2px, filled from the bottom), its words after it
	ab_box(P(8), P(35.797), P(26), P(52), 3, 1, AB_SUB, AB_BG, false);
	int32_t full = P(46), hh = full * (m->fill > 100 ? 100 : m->fill) / 100, bottom = P(35.797) + P(52) - P(3);
	if (hh > 0)
		ab_fill(P(11), bottom - hh, P(20), hh, AB_GREEN);
	ab_text(fb, P(46), ab_baseline(fb, P(34), P(16)), m->volts, AB_TX, 0);
	ab_text(f, P(46), ab_baseline(f, P(54), LH14), m->pct, AB_SUB, 0);
	ab_text(f, P(46), ab_baseline(f, P(72.797), LH14), m->note, AB_SUB, 0);
	// .row: the level's name over a line of what it does, "actuel" on the right of the one in use
	int32_t top[AB_ENERGIE_ROWS], h[AB_ENERGIE_ROWS];
	ab_rows(AB_ENERGIE_ROWS, P(97.594), P(286), P(38), top, h);
	for (int i = 0; i < AB_ENERGIE_ROWS; i++) {
		bool last = i == AB_ENERGIE_ROWS - 1, sel = i == m->sel;
		int32_t inner = h[i] - (last ? 0 : P(1));
		if (sel)
			ab_box(0, top[i], P(220), inner, 3, 1, ab_sel_frame(AB_CTX_APPS), ab_sel_fill(AB_CTX_APPS), true);
		if (!last)
			ab_fill(0, top[i] + h[i] - P(1), P(220), P(1), AB_LN);
		int32_t t = top[i] + ab_center(inner - P(38));
		ab_text(fb, P(5), ab_baseline(fb, t, LH16), m->name[i], AB_TX, 0);
		int32_t base = ab_baseline(f, t + P(22), P(16));
		ab_text(f, P(5), base, m->desc[i], AB_SUB, 0);
		if (i == m->cur)
			ab_text(f, P(215) - ab_text_width(f, "actuel", 0), base, "actuel", sel ? AB_TX : AB_SUB, 0);
	}
	bar_back("Retour");
}

// --- Info ---

void ab_info_draw(const ab_info_t *m)
{
	gfx_clear(AB_BG);
	ab_title(m->title);
	// .hint, margin 20px 8px, centered between the title and the bar
	int n = wrap(&ab_font_r14, 0, 0, HINT_LH, P(194), m->text, AB_SUB, false);
	int32_t hbox = P(6) + n * HINT_LH;
	int32_t top = P(24) + ab_center(P(262) - hbox - P(40)) + P(20);
	hint(top, P(13), P(194), m->text);
	bar_back("Retour");
}

// --- Affichage ---

const char *const ab_aff_bl_names[AB_AFF_BL] = { "1 s", "3 s", "5 s", "10 s", "20 s", "30 s", "1 min", "Toujours" };

typedef struct {
	const char *name;
	color_t tb, tl, tt, ts, t1, t2, t3, t4, tf;
} theme_t;

static const theme_t themes[4] = {
	{ "Dark", RGB565(0x0B, 0x0D, 0x10), RGB565(0x2A, 0x2F, 0x36), RGB565(0xF0, 0xF3, 0xF6), RGB565(0x9A, 0xA3, 0xAE),
	  RGB565(0x4D, 0xA3, 0xFF), RGB565(0x45, 0xD6, 0xA0), RGB565(0xF5, 0xC5, 0x42), RGB565(0xB5, 0x9C, 0xFF),
	  RGB565(0x08, 0x12, 0x1F) },
	{ "Sun", RGB565(0xEA, 0xF6, 0xFB), RGB565(0x9F, 0xD3, 0xE6), RGB565(0x07, 0x26, 0x3A), RGB565(0x2E, 0x5A, 0x73),
	  RGB565(0x0A, 0x7C, 0xFF), RGB565(0x00, 0x9E, 0x78), RGB565(0xEA, 0x62, 0x00), RGB565(0x7B, 0x3F, 0xF2),
	  RGB565(0xFF, 0xFF, 0xFF) },
	{ "Night", RGB565(0x00, 0x00, 0x00), RGB565(0x12, 0x3A, 0x33), RGB565(0x3E, 0x8F, 0x7A), RGB565(0x2C, 0x6A, 0x5A),
	  RGB565(0x3E, 0x8F, 0x7A), RGB565(0x3E, 0x8F, 0x7A), RGB565(0x4C, 0x8F, 0xA6), RGB565(0x2F, 0x6E, 0x86),
	  RGB565(0x00, 0x00, 0x00) },
	{ "Old", RGB565(0xB8, 0xC2, 0xA0), RGB565(0x5E, 0x6A, 0x4E), RGB565(0x1B, 0x24, 0x16), RGB565(0x3A, 0x46, 0x32),
	  RGB565(0x1B, 0x24, 0x16), RGB565(0x1B, 0x24, 0x16), RGB565(0x1B, 0x24, 0x16), RGB565(0x1B, 0x24, 0x16),
	  RGB565(0xB8, 0xC2, 0xA0) },
};

// .th: a theme's thumbnail (50 x 154, 1 px border), its name under it: "GOLF", "Aa", "446.0", the A / B letters and
// four dots in the theme's colors, in the 14 px font
static void thumb(int k, int32_t x, bool sel, bool dim)
{
	const ab_font_t *f = &ab_font_r14;
	const theme_t *t = &themes[k];
	if (sel)
		ab_box(x, P(51), P(50), P(154), 3, 1, fade(ab_sel_frame(AB_CTX_APPS), dim), fade(ab_sel_fill(AB_CTX_APPS), dim),
		       true);
	else
		ab_box(x, P(51), P(50), P(154), 3, 1, fade(AB_LN, dim), AB_BG, false);
	ab_box(x + P(4), P(55), P(42), P(129.609), 2, 1, fade(t->tl, dim), fade(t->tb, dim), true);
	int32_t cx = x + P(25);
	text_c(f, cx, P(69), "GOLF", fade(t->tt, dim));
	text_c(f, cx, P(93), "Aa", fade(t->ts, dim));
	text_c(f, cx, P(114.7), "446.0", fade(t->ts, dim));
	ab_box(x + P(10.5), P(139.266), P(13), P(13), 2, 0, AB_BG, fade(t->t1, dim), true);
	ab_box(x + P(26.5), P(139.266), P(13), P(13), 2, 0, AB_BG, fade(t->t3, dim), true);
	int32_t lt = P(139.266) + ab_center(P(13) - LH14);
	text_c(f, x + P(17), lt, "A", fade(t->tf, dim));
	text_c(f, x + P(33), lt, "B", fade(t->tf, dim));
	const color_t dots[4] = { t->t1, t->t2, t->t3, t->t4 };
	for (int i = 0; i < 4; i++)
		ab_box(x + P(6.5) + i * P(10), P(162.922), P(7), P(7), 3, 0, AB_BG, fade(dots[i], dim), true);
	text_c(f, cx, P(185.4), t->name, fade(AB_TX, dim));
}

void ab_affichage_draw(const ab_affichage_t *m)
{
	char b[8];
	gfx_clear(AB_BG);
	ab_title("AFFICHAGE");
	uint8_t th = m->theme < 4 ? m->theme : 0, bl = m->bl < AB_AFF_BL ? m->bl : AB_AFF_BL - 1;
	uint8_t lum = m->lum < AB_AFF_LUM ? m->lum : AB_AFF_LUM - 1;
	sub2(P(24), "Thème", themes[th].name, m->sel != 0);
	// .ths: four columns, padding 5px 4px, 4 px apart
	for (int i = 0; i < 4; i++)
		thumb(i, P(4) + i * P(54), i == th, m->sel != 0);
	sub2(P(210), "Rétroéclairage", ab_aff_bl_names[bl], m->sel != 1);
	seg(P(232), AB_AFF_BL, bl + 1, m->sel != 1);
	b[0] = (char)('1' + lum);
	b[1] = '\0';
	sub2(P(248), "Luminosité", b, m->sel != 2);
	seg(P(270), AB_AFF_LUM, lum + 1, m->sel != 2);
	bar_back("Retour");
}

// --- Touches ---

const char *const ab_touches_fns[AB_TOUCHES_FNS] = { "Monitor", "Rien", "Scan", "Discret", "Puissance", "Emettre A/B",
						     "Noter", "Couper widget", "Ecrire msg" };

// The radio's side as the simulator draws it (svg.rside, 60 x 80 drawn 48 x 64 at 16, 113.391): tenths of its units
#define SVX(v)		(P(16) + (int32_t)(v) * 1024 / 100)
#define SVY(v)		(P(113.391) + (int32_t)(v) * 1024 / 100)
#define SVL(v)		((int32_t)(v) * 1024 / 100)

static void rside(uint8_t key)
{
	ab_box(SVX(380), SVY(0), SVL(60), SVL(180), 2, 0, AB_BG, AB_DIM, true);		// antenna
	ab_box(SVX(200), SVY(100), SVL(80), SVL(70), 2, 0, AB_BG, AB_DIM, true);	// knob
	ab_box(SVX(140), SVY(160), SVL(360), SVL(620), 5, 1, AB_SUB, AB_BG, false);	// body
	ab_box(SVX(190), SVY(210), SVL(260), SVL(170), 2, 1, AB_LN, AB_BG, false);	// screen
	for (int r = 0; r < 4; r++)
		for (int c = 0; c < 3; c++)
			ab_box(SVX(230 + c * 90 - 22), SVY(460 + r * 80 - 22), SVL(44), SVL(44), 2, 0, AB_BG, AB_DIM, true);
	ab_box(SVX(90), SVY(260), SVL(50), SVL(150), 2, 0, AB_BG, AB_DIM, true);	// PTT
	ab_box(SVX(100), SVY(450), SVL(40), SVL(80), 1, 0, AB_BG, key == 0 ? AB_GREEN : AB_SUB, true);
	ab_box(SVX(100), SVY(560), SVL(40), SVL(80), 1, 0, AB_BG, key == 1 ? AB_GREEN : AB_SUB, true);
}

void ab_touches_draw(const ab_touches_t *m)
{
	const ab_font_t *f = &ab_font_r14;
	static const char *const help[AB_TOUCHES_FNS] = { "Entend tout, souffle compris", "La touche ne fait rien",
							  "Lance ou arrête le scan", "Ecran, bips, LED coupés",
							  "Basse, moyenne, haute", "Passe l'émission sur A ou B",
							  "Note la fréquence du scan", "Coupe le son du widget",
							  "Ouvre l'écriture" };
	const char *h = help[m->sel < AB_TOUCHES_FNS ? m->sel : 0];
	gfx_clear(AB_BG);
	ab_title("TOUCHES");
	// .tk fills what the hint leaves above the bar, 224.781 px at least (a longer hint then runs under the bar)
	int32_t hint_h = P(6) + wrap(f, 0, 0, HINT_LH, P(210), h, AB_SUB, false) * HINT_LH;
	int32_t tk_h = P(262) - hint_h < P(224.781) ? P(224.781) : P(262) - hint_h;
	// .side: 72 px, 1 px border, PTT / SK1 / SK2 (the key being set framed), the radio, "Appuyer sur la touche"
	ab_box(P(4), P(29), P(72), tk_h - P(10), 3, 1, AB_LN, AB_BG, false);
	static const char *const keys[3] = { "PTT", "SK1", "SK2" };
	for (int i = 0; i < 3; i++) {
		int32_t y = P(36) + i * P(23.797);
		bool on = i == m->key + 1;
		if (on)
			ab_box(P(9), y, P(62), P(18.797), 3, 1, ab_sel_frame(AB_CTX_APPS), ab_sel_fill(AB_CTX_APPS), true);
		else
			ab_box(P(9), y, P(62), P(18.797), 3, 1, AB_SUB, AB_BG, false);
		text_c(f, P(40), y + P(1), keys[i], on ? AB_TX : AB_SUB);
	}
	rside(m->key);
	(void)wrap(f, P(9), P(186.391), LH14, P(62), "Appuyer sur la touche", AB_DIM, true);
	// the functions, six at a time, 28 px each; the key's own marked ✓. The column is 136 px, wider when a name
	// doesn't fit (its padding and the empty value's 6 px gap around it), past the screen's edge
	uint8_t first = m->sel > AB_TOUCHES_SHOWN - 1 ? (uint8_t)(m->sel - (AB_TOUCHES_SHOWN - 1)) : 0;
	char label[AB_TOUCHES_SHOWN][AB_TEXT_MAX];
	int32_t w = P(136);
	int n = 0;
	for (; n < AB_TOUCHES_SHOWN && first + n < AB_TOUCHES_FNS; n++) {
		strcpy(label[n], ab_touches_fns[first + n]);
		if (first + n == m->cur)
			strcat(label[n], " ✓");
		int32_t lw = ab_text_width(&ab_font_b16, label[n], 0) + P(18);
		if (lw > w)
			w = lw;
	}
	for (int j = 0; j < n; j++)
		lr(P(80), P(29) + j * P(28), w, P(28), 0, label[j], "", first + j == m->sel, j == n - 1);
	hint(P(24) + tk_h, P(5), P(210), h);
	bar_back("Retour");
}

// --- Langue ---

// .cb: 11 x 11, 1 px border, radius 2; checked: filled, with a 2 px ring of what is behind it
static void checkbox(int32_t x, int32_t y, bool on, color_t behind)
{
	ab_box(x, y, P(11), P(11), 2, 1, AB_TX, behind, on);
	if (on) {
		ab_fill(x + P(1), y + P(1), P(9), P(9), behind);
		ab_fill(x + P(3), y + P(3), P(5), P(5), AB_TX);
	}
}

void ab_langue_draw(const ab_langue_t *m)
{
	gfx_clear(AB_BG);
	ab_title("LANGUE");
	hint(P(30), P(10), P(200), "La langue des écrans.");
	static const char *const name[2] = { "Français", "English" };
	int32_t top[2], h[2];
	rows(2, P(59.5), P(245), P(34), top, h);
	for (int i = 0; i < 2; i++) {
		bool sel = i == m->sel, last = i == 1;
		lr(0, top[i], P(220), h[i], P(17), name[i], "", sel, last);
		int32_t inner = h[i] - (last ? 0 : P(1));
		checkbox(P(6), top[i] + ab_center(inner - LH16) + P(5), i == m->cur,
			 sel ? ab_sel_frame(AB_CTX_APPS) : AB_BG);
	}
	hint(P(245), P(5), P(210), "Termes radio classiques gardés.");
	bar_back("Retour");
}

// --- Mode discret ---

static void dot(int32_t x, int32_t y, color_t c, bool filled)
{
	ab_box(x, y, P(7), P(7), 3, 1, c, c, filled);
}

// ♪ (not in the fonts): a note in its place
static void note(int32_t x, int32_t y, color_t c)
{
	ab_fill(x + P(4), y, P(1), P(7), c);
	ab_fill(x + P(4), y, P(3), P(1), c);
	ab_box(x + P(1), y + P(6), P(4), P(3), 1, 0, c, c, true);
}

// .pv: a 101 x 187.5 box (green when selected): the screen as it would look (lit, or black with DISCRET), what the
// LED and the beeps do, and its name ("actuel" under it for the mode in use)
static void preview(int32_t x, bool lit, bool sel, bool cur)
{
	const ab_font_t *f = &ab_font_r14;
	ab_box(x, P(32), P(101), P(187.5), 3, 1, sel ? AB_GREEN : AB_LN, AB_BG, false);
	int32_t lab = cur ? P(33.594) : P(16.797);
	int32_t ih = P(177.5) - lab - P(4), ib = P(37) + ih;
	int32_t ind = ib - P(6) - P(31.781);
	if (lit) {
		ab_box(x + P(5), P(37), P(91), ih, 2, 1, AB_BLUE, AB_SUR, true);
		ab_box(x + P(10), P(43), P(81), P(57.188), 2, 1, AB_BLUE, AB_SUR, false);
		ab_box(x + P(15), P(47), P(10), P(13), 1, 0, AB_BG, AB_BLUE, true);
		int32_t lt = P(47) + ab_center(P(13) - LH14);
		text_c(f, x + P(20), lt, "A", AB_BFG);
		ab_text(f, x + P(28), ab_baseline(f, lt, LH14), "TACFOR", AB_SUB, 0);
		ab_text(&ab_font_b16, x + P(15), ab_baseline(&ab_font_b16, P(61), LH16), "GOLF", AB_TX, 0);
		ab_text(f, x + P(15), ab_baseline(f, P(80.5), LH14), "438.250", AB_TX, 0);
	} else {
		ab_box(x + P(5), P(37), P(91), ih, 2, 0, AB_BG, RGB565(0, 0, 0), true);
		int32_t mh = ind - P(14) - P(43);
		ab_box(x + P(10), P(43), P(81), mh, 2, 1, RGB565(0x1A, 0x1D, 0x21), RGB565(0, 0, 0), false);
		text_c(f, x + P(50.5), P(43) + ab_center(mh - LH14), "DISCRET", AB_LN);
	}
	// .ind: two lines 14.4 px high, 3 px apart, from ind
	color_t led = lit ? AB_GREEN : AB_DIM, beep = lit ? AB_TX : AB_DIM;
	int32_t l1 = ind - P(1.2), l2 = ind + P(17.391) - P(1.2);
	dot(x + P(11), l1 + P(5), led, lit);
	ab_text(f, x + P(24.4), ab_baseline(f, l1, LH14), "LED", led, 0);
	if (lit)
		note(x + P(10), l2 + P(4), beep);
	else
		ab_text(f, x + P(10), ab_baseline(f, l2, LH14), "✕", beep, 0);
	ab_text(f, x + P(24.4), ab_baseline(f, l2, LH14), "bips", beep, 0);
	int32_t nt = P(214.5) - lab;
	text_c(f, x + P(50.5), nt, lit ? "Normal" : "Discret", AB_TX);
	if (cur)
		text_c(f, x + P(50.5), nt + P(16.797), "actuel", AB_SUB);
}

void ab_discretc_draw(const ab_discretc_t *m)
{
	gfx_clear(AB_BG);
	ab_title("MODE DISCRET");
	preview(P(6), true, m->sel == 0, !m->disc);
	preview(P(113), false, m->sel == 1, m->disc);
	hint(P(227.5), P(5), P(210), "Ecran, bips et LED coupés. La radio continue d'écouter.");
	bar_back("Annuler");
}
