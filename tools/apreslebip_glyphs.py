#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Après le bip
"""Glyphs as Chrome draws them, for core/ui/ab_text.c: the UI's text then matches the web simulator's to the pixel.

    tools/apreslebip_glyphs.py --out core/ui/ab_font_data.c [--chrome PATH] [--keep DIR]

For each font of FONTS, every character of CHARS is drawn by headless Chrome (the simulator's CSS font, white on black,
device scale 1) at PHASES horizontal sub-pixel offsets when the advance isn't a whole pixel, then read back from the
screenshot as 16 levels of coverage. A glyph is stored as its inked box: left and top relative to the pen position on
the baseline, width, height, and rows of 4-bit coverage (high nibble left). Needs network access for the web font.
"""
import argparse
import json
import math
import os
import struct
import subprocess
import sys
import tempfile
import zlib

CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
FONT_CSS = "https://fonts.googleapis.com/css2?family=JetBrains+Mono:wght@400;700&display=swap"
FAMILY = '"JetBrains Mono",ui-monospace,monospace'
# JetBrains Mono's vertical metrics (hhea, units of the em): the CSS line box puts the baseline at
# top + (line_height - (ASC + DESC) * size) / 2 + ASC * size
ASC, DESC = 1.02, 0.30
ADV = 0.6			# advance, in ems (a monospaced font)

# name, CSS px size, weight, and the characters it holds when not all of CHARS (the others are drawn as nothing)
FONTS = [
	("r14", 14.0, 400, None),	# the design system: running text 14 px
	("b16", 16.0, 700, None),	# list names 16 px bold
	("b40", 40.0, 700, None),	# the large name 40 px bold
	("b22", 22.0, 700, "ABSE"),	# the card's letter in a choice (.opt .lt.big)
	("r17", 16.8, 400, "⌂◎"),	# the bar's icons, scaled 1.2 (.bb b.ic)
	("r21", 21.0, 400, "*"),	# the bar's star, scaled 1.5 (.bb b.ic.st)
]
PHASES = 1	# one position a glyph: no sub-pixel copies (the screens need not match Chrome to the sub-pixel)

# Text colors and a background each is drawn on, for the tone curves: Skia changes the coverage with the text's
# luminance, so a glyph taken white on black is mapped through its color's curve (16 levels in, 16 out)
TONES = [
	("F0F3F6", "111418"), ("9AA3AE", "111418"), ("5A616B", "111418"), ("08121F", "4DA3FF"), ("4DA3FF", "111418"),
	("45D6A0", "111418"), ("F5C542", "111418"), ("E5484D", "111418"), ("B59CFF", "111418"), ("FFFFFF", "E5484D"),
	# the other themes' text colors (core/ui/ab_theme.c): Sun, Night, Old, on their background (bfg on their blue)
	("07263A", "EAF6FB"), ("2E5A73", "EAF6FB"), ("86AFC2", "EAF6FB"), ("0A7CFF", "EAF6FB"), ("009E78", "EAF6FB"),
	("EA6200", "EAF6FB"), ("F2294E", "EAF6FB"), ("7B3FF2", "EAF6FB"),
	("3E8F7A", "000000"), ("2C6A5A", "000000"), ("18392F", "000000"), ("000000", "3E8F7A"), ("4C8FA6", "000000"),
	("5AA390", "000000"), ("2F6E86", "000000"),
	("1B2416", "B8C2A0"), ("3A4632", "B8C2A0"), ("76826A", "B8C2A0"), ("B8C2A0", "1B2416"),
]
TONE_TEXT = "".join(chr(c) for c in range(0x21, 0x7F))

# ASCII, then what French and the UI's signs need
CHARS = [chr(c) for c in range(0x20, 0x7F)] + list("àâäçéèêëîïôöùûüÿœæÀÂÄÇÉÈÊËÎÏÔÖÙÛÜŸŒÆ·…←↑→↓▲▼✓✕◎⌂°±«»’–—≡")


def png_read(path):
	"""RGBA rows of an 8-bit RGB / RGBA, non-interlaced PNG (Chrome's screenshots)"""
	d = open(path, "rb").read()
	assert d[:8] == b"\x89PNG\r\n\x1a\n"
	pos, idat, w = 8, b"", 0
	while pos < len(d):
		n, kind = struct.unpack(">I4s", d[pos:pos + 8])
		body = d[pos + 8:pos + 8 + n]
		if kind == b"IHDR":
			w, h, depth, ctype, _, _, inter = struct.unpack(">IIBBBBB", body)
			assert depth == 8 and ctype in (2, 6) and inter == 0, (depth, ctype, inter)
			bppx = 4 if ctype == 6 else 3
		elif kind == b"IDAT":
			idat += body
		pos += 12 + n
	raw = zlib.decompress(idat)
	stride = w * bppx
	rows, prev, i = [], bytearray(stride), 0
	for _ in range(h):
		f = raw[i]
		line = bytearray(raw[i + 1:i + 1 + stride])
		i += 1 + stride
		for x in range(stride):
			a = line[x - bppx] if x >= bppx else 0
			b = prev[x]
			c = prev[x - bppx] if x >= bppx else 0
			if f == 1:
				line[x] = (line[x] + a) & 255
			elif f == 2:
				line[x] = (line[x] + b) & 255
			elif f == 3:
				line[x] = (line[x] + (a + b) // 2) & 255
			elif f == 4:
				p = a + b - c
				pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
				line[x] = (line[x] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
		rows.append([tuple(line[x * bppx:x * bppx + 3]) for x in range(w)])
		prev = line
	return w, h, rows


def layout(size):
	"""The cell each glyph is drawn in: wide and tall enough for any ink around the pen"""
	cw = int(size * 1.6) + 6
	ch = int(size * 2.0) + 6
	return cw, ch


def page(fonts, cols):
	parts = ['<!DOCTYPE html><html><head><meta charset="utf-8"><link rel="stylesheet" href="%s">' % FONT_CSS,
		 "<style>html,body{margin:0;background:#000}div{position:absolute;white-space:pre;color:#fff;"
		 "font-family:%s;line-height:1}</style></head><body>" % FAMILY]
	y = 0
	boxes = []
	for name, size, weight, only in fonts:
		cw, ch = layout(size)
		phases = 1 if abs(size * ADV - round(size * ADV)) < 1e-6 else PHASES
		for ph in range(phases):
			for k, c in enumerate(CHARS):
				if only is not None and c not in only:
					continue
				col, row = k % cols, k // cols
				x0, y0 = col * cw, y + row * ch
				# the pen, inside the cell: a whole pixel plus the phase
				pen_x = x0 + int(size * 0.5 + 1) + ph / phases
				# line-height 1: Chrome centers the content box of the font's whole-pixel ascent and descent in it and
				# paints the baseline on its top's pixel plus that offset cut to a whole pixel (ab_baseline); the box's
				# top is a whole pixel, so the baseline falls exactly on base
				base = y0 + int(size * 1.2 + 2)
				asc_i, desc_i = round(ASC * size), round(DESC * size)
				top = base - math.floor((size - asc_i - desc_i) / 2 + asc_i)
				esc = c.replace("&", "&amp;").replace("<", "&lt;")
				parts.append('<div style="left:%.4fpx;top:%.4fpx;font-size:%.4fpx;font-weight:%d">%s</div>' %
					     (pen_x, top, size, weight, esc))
				boxes.append((name, ph, phases, c, x0, y0, cw, ch, pen_x, base))
			y += ((len(CHARS) + cols - 1) // cols) * ch
	parts.append("</body></html>")
	return "".join(parts), y, boxes


def tone_page(size=14.0, weight=400):
	"""The same line white on black, then in each tone's colors: pixel for pixel comparable"""
	lh = int(size * 2)
	parts = ['<!DOCTYPE html><html><head><meta charset="utf-8"><link rel="stylesheet" href="%s">' % FONT_CSS,
		 "<style>html,body{margin:0;background:#000}div{position:absolute;left:0;white-space:pre;"
		 "font-family:%s;font-size:%.2fpx;font-weight:%d;line-height:%dpx;padding:0 4px}</style></head><body>" %
		 (FAMILY, size, weight, lh)]
	pairs = [("FFFFFF", "000000")] + TONES
	for i, (fg, bg) in enumerate(pairs):
		parts.append('<div style="top:%dpx;color:#%s;background:#%s">%s</div>' %
			     (i * lh, fg, bg, TONE_TEXT.replace("&", "&amp;").replace("<", "&lt;")))
	parts.append("</body></html>")
	width = int(len(TONE_TEXT) * size * ADV + 16)
	return "".join(parts), width, len(pairs) * lh, lh


def tones(chrome, d):
	html, width, height, lh = tone_page()
	hp, pp = os.path.join(d, "tones.html"), os.path.join(d, "tones.png")
	open(hp, "w", encoding="utf-8").write(html)
	subprocess.run([chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1",
			"--window-size=%d,%d" % (width, height), "--virtual-time-budget=10000", "--screenshot=" + pp,
			"file://" + hp], check=True, capture_output=True)
	_, _, rows = png_read(pp)
	out = []
	for i, (fg, bg) in enumerate(TONES):
		f = [int(fg[k:k + 2], 16) for k in (0, 2, 4)]
		b = [int(bg[k:k + 2], 16) for k in (0, 2, 4)]
		ch = max(range(3), key=lambda k: abs(f[k] - b[k]))	# the channel that tells them apart best
		sums, counts = [0.0] * 16, [0] * 16
		for dy in range(lh):
			for x in range(width):
				white = rows[dy][x][0]
				lvl = (white + 8) // 17
				p = rows[(i + 1) * lh + dy][x][ch]
				a = (p - b[ch]) / (f[ch] - b[ch])
				sums[lvl] += a
				counts[lvl] += 1
		lut = []
		for lvl in range(16):
			if counts[lvl] == 0 or lvl in (0, 15):
				lut.append(lvl)
			else:
				lut.append(max(0, min(15, round(sums[lvl] / counts[lvl] * 15))))
		out.append((fg, lut))
	return out


def main():
	ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
	ap.add_argument("--out", required=True)
	ap.add_argument("--chrome", default=CHROME)
	ap.add_argument("--keep", help="keep the page and the screenshot in this directory")
	a = ap.parse_args()
	cols = 24
	width = max(layout(f[1])[0] for f in FONTS) * cols
	html, height, boxes = page(FONTS, cols)
	d = a.keep or tempfile.mkdtemp()
	os.makedirs(d, exist_ok=True)
	hp, pp = os.path.join(d, "glyphs.html"), os.path.join(d, "glyphs.png")
	open(hp, "w", encoding="utf-8").write(html)
	subprocess.run([a.chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1",
			"--window-size=%d,%d" % (width, height), "--virtual-time-budget=10000", "--screenshot=" + pp,
			"file://" + hp], check=True, capture_output=True)
	w, h, rows = png_read(pp)
	assert (w, h) == (width, height), (w, h, width, height)

	tone_luts = tones(a.chrome, d)
	glyphs = {}
	for name, ph, phases, c, x0, y0, cw, ch, pen_x, base in boxes:
		ink = [(x, y) for y in range(y0, y0 + ch) for x in range(x0, x0 + cw) if rows[y][x][0] >= 8]
		if not ink:
			gl = (0, 0, 0, 0, b"")
		else:
			xa, xb = min(p[0] for p in ink), max(p[0] for p in ink) + 1
			ya, yb = min(p[1] for p in ink), max(p[1] for p in ink) + 1
			gw, gh = xb - xa, yb - ya
			data = bytearray()
			for y in range(ya, yb):
				for x in range(xa, xb, 2):
					hi = (rows[y][x][0] + 8) // 17
					lo = (rows[y][x + 1][0] + 8) // 17 if x + 1 < xb else 0
					data.append(min(hi, 15) << 4 | min(lo, 15))
			# the box relative to the pen's whole pixel (floor) and the baseline's row
			gl = (xa - int(pen_x // 1), ya - int(base // 1), gw, gh, bytes(data))
		glyphs[(name, ph, c)] = gl

	cps = sorted(ord(c) for c in CHARS)
	out = ["// SPDX-License-Identifier: MIT AND OFL-1.1",
	       "// Copyright (c) 2026 Après le bip",
	       "// Generated by tools/apreslebip_glyphs.py from JetBrains Mono (SIL Open Font License 1.1, Copyright 2020 The",
	       "// JetBrains Mono Project Authors) as headless Chrome draws it. Do not edit.",
	       '#include "ab_text.h"', "",
	       "const uint16_t ab_font_cps[%d] = { %s };" % (len(cps), ", ".join("0x%04X" % c for c in cps)),
	       "const uint16_t ab_font_ncp = %d;" % len(cps), ""]
	out.append("// Coverage in, coverage out, for each text color (RGB565): Skia's contrast for that luminance")
	out.append("const ab_tone_t ab_tones[%d] = {" % len(tone_luts))
	for fg, lut in tone_luts:
		r8, g8, b8 = (int(fg[k:k + 2], 16) for k in (0, 2, 4))
		out.append("\t{ 0x%04X, { %s } },	// #%s" % (((r8 >> 3) << 11) | ((g8 >> 2) << 5) | (b8 >> 3),
							  ", ".join(str(v) for v in lut), fg))
	out.append("};")
	out.append("const uint8_t ab_ntones = %d;" % len(tone_luts))
	out.append("")
	for name, size, weight, only in FONTS:
		phases = 1 if abs(size * ADV - round(size * ADV)) < 1e-6 else PHASES
		blob, recs = bytearray(), []
		for ph in range(phases):
			for cp in cps:
				x, y, gw, gh, data = glyphs.get((name, ph, chr(cp)), (0, 0, 0, 0, b""))
				recs.append("{ %d, %d, %d, %d, %d }" % (len(blob), x, y, gw, gh))
				blob += data
		out.append("static const uint8_t %s_bits[%d] = {" % (name, max(len(blob), 1)))
		for i in range(0, len(blob), 24):
			out.append("\t" + ", ".join("0x%02X" % b for b in blob[i:i + 24]) + ",")
		out.append("};")
		out.append("static const ab_glyph_t %s_glyphs[%d] = {" % (name, len(recs)))
		for i in range(0, len(recs), 6):
			out.append("\t" + ", ".join(recs[i:i + 6]) + ",")
		out.append("};")
		# ascent and descent in whole pixels: Chrome rounds the font's metrics before it lays out a line
		out.append("const ab_font_t ab_font_%s = { %d, %d, %d, %d, %d, %s_glyphs, %s_bits };" %
			   (name, round(size * 64), round(size * ADV * 4096), round(ASC * size) * 64, round(DESC * size) * 64,
			    phases, name, name))
		out.append("")
	open(a.out, "w", encoding="utf-8").write("\n".join(out))
	print("%s: %d fonts, %d characters" % (a.out, len(FONTS), len(cps)))


if __name__ == "__main__":
	main()
