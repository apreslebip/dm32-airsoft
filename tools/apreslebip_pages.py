#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Après le bip
"""Cuts the built site down to the DM-32UV install page, for GitHub Pages.

    site/build.py --out build/site --firmware build/dist
    tools/apreslebip_pages.py [--site build/site] [--out build/pages]

Keeps the install page, its scripts, styles and data, and the release images. Lists the DM-32UV only, with the
airsoft build only. The page is labeled as this project's, based on RadioFoundry, and links to no page it doesn't ship.
"""
import argparse
import json
import os
import re
import shutil

BOARD = "dm32"
VARIANT = "airsoft"
NAME = "DM-32 Airsoft"
REPO = "https://github.com/apreslebip/dm32-airsoft"
UPSTREAM = "https://github.com/radiofoundry/radiofoundry"


def load(p):
	with open(p) as f:
		return json.load(f)


def save(p, d):
	with open(p, "w") as f:
		json.dump(d, f, separators=(",", ":"))


def sub1(pattern, repl, text):
	"""re.sub that must replace exactly once: a page that changed upstream stops the build instead of shipping wrong"""
	out, n = re.subn(pattern, repl, text, count=1, flags=re.S)
	if n != 1:
		raise SystemExit("no match in the install page for: %s" % pattern[:60])
	return out


def main():
	ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
	ap.add_argument("--site", default="build/site")
	ap.add_argument("--out", default="build/pages")
	a = ap.parse_args()
	if os.path.exists(a.out):
		shutil.rmtree(a.out)
	os.makedirs(a.out)
	for d in ("flash", "static", "data", "firmware"):
		src = os.path.join(a.site, d)
		if os.path.isdir(src):
			shutil.copytree(src, os.path.join(a.out, d))
	if not os.path.isdir(os.path.join(a.out, "firmware")):
		raise SystemExit("no firmware/ in %s: build the site with --firmware" % a.site)

	data = os.path.join(a.out, "data")
	r = load(os.path.join(data, "radios.json"))
	r["radios"] = [x for x in r["radios"] if x["id"] == BOARD]
	r["planned"] = []
	save(os.path.join(data, "radios.json"), r)
	v = load(os.path.join(data, "variants.json"))
	v["variants"] = [x for x in v["variants"] if x["id"] == VARIANT]
	if not v["variants"]:
		raise SystemExit("no %s variant in variants.json" % VARIANT)
	save(os.path.join(data, "variants.json"), v)
	rel = load(os.path.join(data, "releases.json"))
	rel["releases"] = [x for x in rel["releases"] if x["board"] == BOARD]
	if not rel["releases"]:
		raise SystemExit("no %s release in releases.json" % BOARD)
	save(os.path.join(data, "releases.json"), rel)
	s = load(os.path.join(data, "site.json"))
	s["repo"] = REPO
	s["languages"] = ["en"]
	s["reports"] = {"sentry_dsn": ""}
	save(os.path.join(data, "site.json"), s)

	page = os.path.join(a.out, "flash", "index.html")
	with open(page) as f:
		h = f.read()
	h = h.replace("· RadioFoundry", "· " + NAME)
	h = re.sub(r'<meta (property|name)="(og|twitter):[^>]*>\s*', "", h)
	h = re.sub(r'<link rel="alternate"[^>]*>\s*', "", h)
	h = re.sub(r'<span>Radio<b>Foundry</b>\s*</span>', "<span>%s</span>" % NAME, h)
	h = h.replace('href="../index.html"', 'href="./"')
	h = re.sub(r'<nav id="site-nav".*?</nav>', "", h, flags=re.S)
	h = re.sub(r'<button class="nav-toggle".*?</button>', "", h, flags=re.S)
	h = re.sub(r'<details class="lang-switch">.*?</details>', "", h, flags=re.S)
	h = h.replace('<main id="main">', '<main id="main">\n<p class="wrap small">%s is based on <a href="%s">RadioFoundry</a> '
		'(MIT license), not an official RadioFoundry release. Source: <a href="%s">%s</a>.</p>' % (NAME, UPSTREAM, REPO, REPO[8:]), 1)
	# This page reports nothing and has no team on call: say so, and send questions to this project's issues
	issues = REPO + "/issues"
	h = sub1(r'<h3>If Something Goes Wrong</h3>\s*<p>.*?</p>\s*<p class="beta-links">.*?</p>',
		'<h3>If Something Goes Wrong</h3>\n\t<p>If a step fails, try it again: that is safe. For a question or a problem, '
		'<a href="%s" target="_blank" rel="noopener">open an issue on GitHub</a>.</p>' % issues, h)
	h = sub1(r'(<summary>How can I give feedback\?</summary>)\s*<p>.*?</p>\s*<p class="beta-links">.*?</p>',
		r'\1\n\t\t<p>Open an issue on <a href="%s" target="_blank" rel="noopener">GitHub</a>. This page sends no report by '
		'itself.</p>' % issues, h)
	h = sub1(r'<a class="help-card" href="https://www\.facebook\.com/[^"]*".*?</a>\s*', "", h)
	h = sub1(r'<details class="wrap flash-log small">.*?</details>',
		'<p class="wrap small">This page sends nothing anywhere. Your firmware files, backups and radio data stay on '
		'this computer.</p>', h)
	h = sub1(r'<p>RadioFoundry is MIT licensed · .*?</p>',
		'<p>%s, based on <a href="%s">RadioFoundry</a> · MIT license · <a href="%s">Source code</a> · '
		'<a href="https://radiofoundry.org/docs/">RadioFoundry docs</a></p>' % (NAME, UPSTREAM, REPO), h)
	h = h.replace('href="../docs/', 'href="https://radiofoundry.org/docs/')
	if "facebook.com" in h:
		raise SystemExit("a Facebook link is left in the page")
	with open(page, "w") as f:
		f.write(h)
	with open(os.path.join(a.out, "index.html"), "w") as f:
		f.write('<!doctype html><meta charset="utf-8"><title>%s</title><meta http-equiv="refresh" content="0; url=flash/">'
			'<a href="flash/">%s</a>\n' % (NAME, NAME))
	open(os.path.join(a.out, ".nojekyll"), "w").close()
	shutil.copy(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "LICENSE"), os.path.join(a.out, "LICENSE.txt"))
	print("pages: %s" % a.out)


if __name__ == "__main__":
	main()
