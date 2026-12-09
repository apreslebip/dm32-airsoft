#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Après le bip
"""Compares a screen drawn by the firmware (tests/host/abHomeRender, a PPM) with the web simulator's screenshot of the
same scene (a PNG from headless Chrome at device scale 1), both quantized to RGB565 as the panel shows them.

    tools/apreslebip_compare.py FIRMWARE.ppm SIMULATOR.png [--out DIFF.png] [--scale 3]

Prints how many pixels differ and by how much. --out writes the simulator, the firmware and the difference side by
side (differences in red, scaled up), for looking at.
"""
import argparse
import struct
import sys
import zlib


def png_rgb(path):
	d = open(path, "rb").read()
	pos, idat = 8, b""
	while pos < len(d):
		n, kind = struct.unpack(">I4s", d[pos:pos + 8])
		body = d[pos + 8:pos + 8 + n]
		if kind == b"IHDR":
			w, h, depth, ctype, _, _, inter = struct.unpack(">IIBBBBB", body)
			assert depth == 8 and ctype in (2, 6) and inter == 0
			bp = 4 if ctype == 6 else 3
		elif kind == b"IDAT":
			idat += body
		pos += 12 + n
	raw = zlib.decompress(idat)
	stride, rows, prev, i = w * bp, [], bytearray(w * bp), 0
	for _ in range(h):
		f, line = raw[i], bytearray(raw[i + 1:i + 1 + stride])
		i += 1 + stride
		for x in range(stride):
			a = line[x - bp] if x >= bp else 0
			b, c = prev[x], (prev[x - bp] if x >= bp else 0)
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
		rows.append([tuple(line[x * bp:x * bp + 3]) for x in range(w)])
		prev = line
	return w, h, rows


def ppm_rgb(path):
	d = open(path, "rb").read()
	parts = d.split(b"\n", 3)
	w, h = map(int, parts[1].split())
	px = parts[3]
	return w, h, [[tuple(px[(y * w + x) * 3:(y * w + x) * 3 + 3]) for x in range(w)] for y in range(h)]


def q565(c):
	r, g, b = c
	return ((r * 31 + 127) // 255 * 255 // 31, (g * 63 + 127) // 255 * 255 // 63, (b * 31 + 127) // 255 * 255 // 31)


def png_write(path, w, h, rows):
	raw = b"".join(b"\x00" + bytes(v for px in row for v in px) for row in rows)
	def chunk(k, b):
		return struct.pack(">I", len(b)) + k + b + struct.pack(">I", zlib.crc32(k + b) & 0xFFFFFFFF)
	open(path, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) +
			       chunk(b"IDAT", zlib.compress(raw, 9)) + chunk(b"IEND", b""))


def main():
	ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
	ap.add_argument("fw")
	ap.add_argument("sim")
	ap.add_argument("--out")
	ap.add_argument("--scale", type=int, default=3)
	a = ap.parse_args()
	w, h, fw = ppm_rgb(a.fw)
	w2, h2, sim = png_rgb(a.sim)
	assert (w, h) == (w2, h2), ((w, h), (w2, h2))
	diff, worst, big = 0, 0, 0
	dmap = []
	for y in range(h):
		row = []
		for x in range(w):
			s, f = q565(sim[y][x]), fw[y][x]
			d = max(abs(s[i] - f[i]) for i in range(3))
			diff += d > 8
			big += d > 48
			worst = max(worst, d)
			row.append(d)
		dmap.append(row)
	print("%d x %d: %d pixels differ by more than 8 (%d by more than 48), worst %d" % (w, h, diff, big, worst))
	if a.out:
		k = a.scale
		out = []
		for y in range(h):
			line = []
			for x in range(w):
				line.append(q565(sim[y][x]))
			line.append((255, 255, 255))
			for x in range(w):
				line.append(fw[y][x])
			line.append((255, 255, 255))
			for x in range(w):
				d = dmap[y][x]
				line.append((min(255, d * 2), 0, 0) if d > 8 else (24, 24, 24))
			wide = [p for p in line for _ in range(k)]
			out.extend([wide] * k)
		png_write(a.out, len(out[0]), len(out), out)


if __name__ == "__main__":
	main()
