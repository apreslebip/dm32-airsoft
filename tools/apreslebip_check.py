#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Après le bip
"""Every screen drawn the simulator's way, checked against the simulator itself, pixel by pixel.

    tools/apreslebip_check.py --sim ../index.html [--out DIR] [--chrome PATH]

For each scene of SCENES: headless Chrome draws the web simulator (dm32/index.html, the one source of the design) in
that state at device scale 1, its clock frozen; tests/host/abHomeRender draws the same scene with the firmware's code;
tools/apreslebip_compare.py compares them. Fails when more than SPOTS pixels differ by more than LIMIT of 255: a
misplaced line or box makes hundreds; a glyph JetBrains Mono changes with its neighbours (its contextual alternates,
which glyphs taken one by one don't have) a few. The side-by-side images are kept in --out to look at.
"""
import argparse
import os
import subprocess
import sys
import urllib.parse

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from apreslebip_compare import png_rgb, ppm_rgb, q565  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
LIMIT = 40
SPOTS = 40	# a layout guard: a line or box out of place makes a row of cells (55 across the screen)

# name (abHomeRender's scene), the simulator's state (merged into S; "T-<ms>" is that long before the frozen clock)
SCENES = [
	("home", {}),
	("tx", {"v": "emission", "tx": 1, "txT": "T-5000"}),
	("rx", {"rx": {"on": "A", "who": "Paul", "to": "Golf", "role": "CHEF", "dist": "120 m NE", "t": "T-3000"}}),
	("rx_long", {"rx": {"on": "A", "who": "Q1ABC Joe", "to": "Golf", "role": "CHEF", "dist": "120 m NE", "t": "T-3000"}}),
	("tiles", {"v": "tiles", "sel": 1}),
]


def ref_page(src, out):
	"""The simulator's screen alone at its top left, 1 CSS px a pixel, its clock frozen, its state from #ref=<JSON>"""
	s = open(src, encoding="utf-8").read()

	def rep(a, b):
		nonlocal s
		assert s.count(a) == 1, a[:60]
		s = s.replace(a, b)

	rep("v=h==='ux'?'ux':h==='sim'?'sim':'op';", "v='sim';")
	rep("<head>", "<head><script>Date.now=()=>1e12;</script>")
	rep("</style>", """
:root{--z:1!important}
html,body{margin:0!important;padding:0!important;background:#000!important;overflow:hidden}
.tabs,header,footer,#v-sim>h1,#v-sim>p,#v-sim>.zt,.simlog{display:none!important}
.radio{zoom:1!important;margin:0!important}
.radio>img,.radio>button,.radio>span{display:none!important}
.r2 .scr::after{display:none!important}
.radio .dev{position:fixed!important;left:-4px!important;top:-4px!important;zoom:1!important}
</style>""")
	rep("\n\ndraw();DSN(document);\n}", """

draw();DSN(document);
{const m=location.hash.match(/^#ref=(.*)$/);if(m){const st=JSON.parse(decodeURIComponent(m[1]),(k,v)=>typeof v==='string'&&/^T-\\d+$/.test(v)?1e12-+v.slice(2):v);Object.assign(S,st);draw();}}
}""")
	open(out, "w", encoding="utf-8").write(s)


def main():
	ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
	ap.add_argument("--sim", required=True, help="the web simulator, dm32/index.html")
	ap.add_argument("--out", default=os.path.join(ROOT, "build", "ab-check"))
	ap.add_argument("--chrome", default=CHROME)
	a = ap.parse_args()
	os.makedirs(a.out, exist_ok=True)
	page = os.path.join(a.out, "ref.html")
	ref_page(a.sim, page)
	render = os.path.join(a.out, "abHomeRender")
	ui = os.path.join(ROOT, "core", "ui")
	subprocess.run(["cc", "-std=gnu11", "-O1", "-Wall", "-Wextra", "-Wno-unused-parameter", "-I", ui,
			"-I", os.path.join(ROOT, "hal"), "-I", os.path.join(ROOT, "core"), "-DGFX_INDEXED=1",
			"-DGFX_FB_BYTES=68200u", "-DGFX_MAX_ROWS=320u", "-DCONFIG_FONT_AA=1", "-o", render,
			os.path.join(ROOT, "tests", "host", "abHomeRender.c")] +
		       [os.path.join(ui, f) for f in ("ab_home.c", "ab_call.c", "ab_tiles.c", "ab_text.c", "ab_font_data.c", "gfx.c",
						      "fonts.c")], check=True)
	failed = []
	for name, state in SCENES:
		png = os.path.join(a.out, name + ".png")
		url = "file://" + page + "#ref=" + urllib.parse.quote(__import__("json").dumps(state))
		subprocess.run([a.chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1",
				"--window-size=220,310", "--virtual-time-budget=8000", "--screenshot=" + png, url],
			       check=True, capture_output=True)
		ppm = os.path.join(a.out, name + ".ppm")
		subprocess.run([render, name, ppm], check=True)
		_, _, sim = png_rgb(png)
		_, _, fw = ppm_rgb(ppm)
		# compared in cells 4 px wide and 1 px high (their mean color): glyphs drawn at whole pixels (no sub-pixel
		# copies) differ at their edges and wash out; a line or box a pixel off, up or down, still shows
		worst, where, spots = 0, None, 0
		w = len(sim[0])
		for y in range(len(sim)):
			for x0 in range(0, w, 4):
				xs = range(x0, min(x0 + 4, w))
				ms = [sum(q565(sim[y][x])[i] for x in xs) / len(xs) for i in range(3)]
				mf = [sum(fw[y][x][i] for x in xs) / len(xs) for i in range(3)]
				d = max(abs(ms[i] - mf[i]) for i in range(3))
				spots += d > LIMIT
				if d > worst:
					worst, where = int(d), (x0, y)
		subprocess.run([sys.executable, os.path.join(ROOT, "tools", "apreslebip_compare.py"), ppm, png, "--out",
				os.path.join(a.out, name + "-cmp.png")], check=True, capture_output=True)
		ok = spots <= SPOTS
		print("%-7s %s  worst %3d, %3d pixels over %d%s" % (name, "ok  " if ok else "FAIL", worst, spots, LIMIT,
								      "" if ok else " (worst at %d,%d)" % where))
		if not ok:
			failed.append(name)
	if failed:
		print("off the simulator: %s (side by side in %s)" % (", ".join(failed), a.out))
		sys.exit(1)
	print("every screen matches the simulator")


if __name__ == "__main__":
	main()
