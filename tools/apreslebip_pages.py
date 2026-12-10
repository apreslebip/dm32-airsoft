#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Après le bip
"""Cuts the built site down to the DM-32UV install page, for GitHub Pages.

    site/build.py --out build/site --firmware build/dist
    tools/apreslebip_pages.py [--site build/site] [--out build/pages]

Keeps the install page in French (the site's fr/flash/), its scripts, styles and data, and the release images. Lists
the DM-32UV only, with the airsoft build only. The page is labeled as this project's, based on RadioFoundry, and links
to no page it doesn't ship.
"""
import argparse
import html
import json
import os
import re
import shutil

BOARD = "dm32"
VARIANT = "airsoft"
NAME = "DM-32 Airsoft"
REPO = "https://github.com/apreslebip/dm32-airsoft"
UPSTREAM = "https://github.com/radiofoundry/radiofoundry"
LANG = "fr"		# the page's language: site/i18n/fr.json, built under fr/
I18N = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "site", "i18n")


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
	for d in ("static", "data", "firmware"):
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
	s["languages"] = [l for l in s["languages"] if (l["code"] if isinstance(l, dict) else l) == LANG]
	s["reports"] = {"sentry_dsn": ""}
	s.pop("community", None)		# RadioFoundry's group: questions go to this project's issues
	save(os.path.join(data, "site.json"), s)

	# The French page, one level up: fr/flash/ becomes flash/, so its links into fr/ and to the site root lose a level
	with open(os.path.join(a.site, LANG, "flash", "index.html"), encoding="utf-8") as f:
		h = f.read()
	h = h.replace('"../../%s/' % LANG, '"../').replace('"../../', '"../')
	# a text of the page as the site build put it there: the French, else the English it falls back to
	cat = dict(load(os.path.join(I18N, "en.json")), **load(os.path.join(I18N, LANG + ".json")))
	tr = lambda key: re.escape(cat[key])
	h = h.replace("· RadioFoundry", "· " + NAME)
	h = re.sub(r'<meta (property|name)="(og|twitter):[^>]*>\s*', "", h)
	h = re.sub(r'<link rel="alternate"[^>]*>\s*', "", h)
	h = re.sub(r'<span>Radio<b>Foundry</b>\s*</span>', "<span>%s</span>" % NAME, h)
	h = h.replace('href="../index.html"', 'href="./"')
	h = re.sub(r'<nav id="site-nav".*?</nav>', "", h, flags=re.S)
	h = re.sub(r'<button class="nav-toggle".*?</button>', "", h, flags=re.S)
	h = re.sub(r'<details class="lang-switch">.*?</details>', "", h, flags=re.S)
	h = h.replace('<main id="main">', '<main id="main">\n<p class="wrap small">%s est basé sur <a href="%s">RadioFoundry</a> '
		'(licence MIT), sans être une version officielle de RadioFoundry. Code source : <a href="%s">%s</a>.</p>'
		% (NAME, UPSTREAM, REPO, REPO[8:]), 1)
	# This page reports nothing and has no team on call: say so, and send questions to this project's issues
	issues = REPO + "/issues"
	h = sub1(r'(<h3>%s</h3>)\s*<p>.*?</p>\s*<p class="beta-links">.*?</p>' % tr("flash.beta.help_title"),
		r'\1\n\t<p>Si une étape échoue, vous pouvez la recommencer sans risque. Pour une question ou un problème, '
		'<a href="%s" target="_blank" rel="noopener">ouvrez un ticket sur GitHub</a>.</p>' % issues, h)
	h = sub1(r'(<summary>%s</summary>)\s*<p>.*?</p>\s*<p class="beta-links">.*?</p>' % tr("flash.beta.faq_feedback_q"),
		"\\1\n\t\t<p>Ouvrez un ticket sur <a href=\"%s\" target=\"_blank\" rel=\"noopener\">GitHub</a>. Cette page n’envoie "
		"aucun rapport d’elle-même.</p>" % issues, h)
	h = sub1(r'<a class="help-card" href="https://www\.facebook\.com/[^"]*".*?</a>\s*', "", h)
	h = sub1(r'<details class="wrap flash-log small">.*?</details>',
		'<p class="wrap small">Cette page n’envoie rien sur Internet. Vos fichiers de firmware, vos sauvegardes et les '
		'données de la radio restent sur cet ordinateur.</p>', h)
	h = sub1(r'<p>%s · .*?</p>' % tr("footer.license"),
		'<p>%s, basé sur <a href="%s">RadioFoundry</a> · Licence MIT · <a href="%s">Code source</a> · '
		'<a href="https://radiofoundry.org/docs/">Documentation RadioFoundry (en anglais)</a></p>' % (NAME, UPSTREAM, REPO), h)
	h = h.replace('href="../docs/', 'href="https://radiofoundry.org/docs/')
	# This page sends no report: the privacy note says only what stays on the computer
	priv = cat["flash.start.privacy"]
	ours = ("Le firmware vient de ce site. Votre fichier de firmware d’origine, vos sauvegardes et les données de la "
		"radio restent sur votre ordinateur. Cette page n’envoie aucun rapport.")
	for form in (priv, json.dumps(priv, ensure_ascii=False)[1:-1], json.dumps(priv)[1:-1], html.escape(priv, False)):
		h = h.replace(form, ours)
	if "facebook.com" in h:
		raise SystemExit("a Facebook link is left in the page")
	os.makedirs(os.path.join(a.out, "flash"))
	with open(os.path.join(a.out, "flash", "index.html"), "w", encoding="utf-8") as f:
		f.write(h)
	with open(os.path.join(a.out, "index.html"), "w") as f:
		f.write('<!doctype html><meta charset="utf-8"><title>%s</title><meta http-equiv="refresh" content="0; url=flash/">'
			'<a href="flash/">%s</a>\n' % (NAME, NAME))
	open(os.path.join(a.out, ".nojekyll"), "w").close()
	shutil.copy(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "LICENSE"), os.path.join(a.out, "LICENSE.txt"))
	print("pages: %s" % a.out)


if __name__ == "__main__":
	main()
