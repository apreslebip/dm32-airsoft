#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Après le bip
"""Cuts the built site down to one radio's install page, for GitHub Pages.

    site/build.py --out build/site --firmware build/dist
    tools/apreslebip_pages.py [--site build/site] [--out build/pages]
    tools/apreslebip_pages.py --radio rt6d [--out build/pages-rt6d]

Keeps the install page in French (the site's fr/flash/), its scripts, styles and data, and the release images. Lists
one radio: the DM-32UV with the airsoft build only (default), or the Radtel RT-6D PRO (--radio rt6d), which has no
RadioFoundry board: its entry comes from tools/apreslebip_rt6d.json, and the page backs it up, installs a firmware file
the user picks and puts its original firmware back (site/static/js/flasher/radtelui.js). The page is labeled as this
project's, based on RadioFoundry, and links to no page it doesn't ship. The two pages link to each other: the RT-6D page
is published in rt6d/ of the DM-32 page's gh-pages branch, and the DM-32 build makes it there itself (build/pages/rt6d/),
so pushing build/pages as is never drops the RT-6D page.
"""
import argparse
import html
import json
import os
import sys
import subprocess
import re
import shutil

BOARD = "dm32"
VARIANT = "airsoft"
NAME = "FieldDM"		# the firmware's name on this page (and on the radio: FW_NAME, core/config.h)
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


# The page's own texts, shorter than the site's: a quick utility page (the catalog's keys, in the page's i18n data)
SHORT = {
	"flash.task.update.text": "La radio a déjà %s : elle passe à la dernière version. Canaux et réglages gardés." % NAME,
	"flash.task.install.text": "Première installation, ou nouvelle version de %s." % NAME,
	"flash.original.text": "Remet le firmware Baofeng. Canaux et étalonnage gardés.",
	"flash.task.restart": "Radio bloquée",
	"flash.task.restart.text": "Restée en mode mise à jour : la redémarre.",
	"flash.c7.connect.step_cable": "Branchez le câble sur la prise micro de la radio et sur l’ordinateur.",
	"flash.c7.connect.step_choose": "Cliquez sur « Choisir le câble », puis choisissez-le dans la liste.",
	"flash.c7.visual.cable": "Radio allumée ou éteinte, peu importe.",
	"flash.c7.connect.why_off": "Puis cliquez sur « La radio est éteinte ».",
}


def css_version():
	"""The stylesheet's own hash in its URL, as the site does for its files: a changed sheet is never served from cache"""
	import hashlib
	with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "site", "static", "css", "apreslebip.css"), "rb") as f:
		return hashlib.sha256(f.read()).hexdigest()[:10]


def compact(h):
	"""Our look (static/css/apreslebip.css, the project's fonts) and only what a player needs: a title, one line, the
	tasks"""
	h = h.replace("</head>", '<link rel="preconnect" href="https://fonts.googleapis.com">\n'
		'<link rel="preconnect" href="https://fonts.gstatic.com" crossorigin>\n'
		'<link rel="stylesheet" href="https://fonts.googleapis.com/css2?family=Barlow+Condensed:wght@600'
		'&family=IBM+Plex+Sans:wght@400;600&display=swap">\n'
		'<link rel="stylesheet" href="../static/css/apreslebip.css?v=%s">\n</head>' % css_version(), 1)
	# FieldDM's icon (static/img/fielddm.svg) in place of RadioFoundry's
	h = re.sub(r'<link rel="(icon|apple-touch-icon)"[^>]*>\s*', "", h)
	h = h.replace("</head>", '<link rel="icon" href="../static/img/fielddm.svg" type="image/svg+xml">\n</head>', 1)
	h = sub1(r'<title>.*?</title>', '<title>Firmware de la radio · %s</title>' % NAME, h)
	h = sub1(r'<header class="site-header">.*?</header>\s*', "", h)	# no header: the title says it
	# two columns on a wide window: the firmware and the radio on the left, the tasks then the steps on the right
	h = sub1(r'<section class="wrap section page-head">.*?</section>.*?(<section class="wrap section">.*?</section>)',
		r'<div class="ab-layout">\n<section class="page-head">\n\t<p class="ab-name">Field<b>DM</b></p>\n'
		r'\t<h1>Firmware de la radio</h1>\n\t<p class="lead">Chrome ou Edge sur un ordinateur, câble de '
		r'programmation branché.</p>\n</section>\n'
		r'\1\n</div>', h)
	h = re.sub(r'<dialog id="beta-notice".*?</dialog>\s*', "", h, flags=re.S)	# no beta notice: the page is for players told in person
	h = sub1(r'<footer class="site-footer">.*?</footer>', "", h)	# no footer: LICENSE.txt ships with the page
	m = re.search(r'(<script type="application/json" id="i18n">)(.*?)(</script>)', h, flags=re.S)
	data = json.loads(m.group(2))
	# the page names the firmware by our name: what it calls RadioFoundry is FieldDM
	for k, v in data.items():
		if isinstance(v, str):
			data[k] = v.replace("RadioFoundry", NAME)
	for k, v in SHORT.items():
		if k not in data:
			raise SystemExit("the page has no text %s" % k)
		data[k] = v
	h = h[:m.start(2)] + json.dumps(data, ensure_ascii=False).replace("</", "<\\/") + h[m.end(2):]
	return h


# The other radio's page, linked under the lead: the DM-32 page is the site's root, the RT-6D page sits in rt6d/
OTHER = {
	BOARD: ("../rt6d/flash/", "Pour la Radtel RT-6D PRO, c’est ici."),
	"rt6d": ("../../flash/", "Pour la Baofeng DM-32UV, c’est ici."),
}


def other_link(h, radio):
	"""The link to the other radio's page, on the start screen only (the lead hides once a task starts)"""
	href, text = OTHER[radio]
	return sub1(r'(<p class="lead">.*?</p>)', r'\1\n\t<p class="lead"><a href="%s">%s</a></p>' % (href, text), h)


def sub1(pattern, repl, text):
	"""re.sub that must replace exactly once: a page that changed upstream stops the build instead of shipping wrong"""
	out, n = re.subn(pattern, repl, text, count=1, flags=re.S)
	if n != 1:
		raise SystemExit("no match in the install page for: %s" % pattern[:60])
	return out


# The Radtel RT-6D PRO: its radios.json and flash-boards.json entries, and the page's own texts for it
RT6D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "apreslebip_rt6d.json")
SHORT_RT6D = {
	"flash.task.install.text": "Sauvegarde de la radio, puis installation d’un fichier de firmware (.bin).",
	"flash.task.backup.text": "Canaux, réglages et étalonnage dans un fichier.",
	"flash.original.text": "Remet le firmware Radtel, à partir de son programme de mise à jour.",
	"flash.task.restart": "Radio bloquée",
	"flash.task.restart.text": "Restée en mode mise à jour : la redémarre.",
}


def main():
	global SHORT
	ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
	ap.add_argument("--site", default="build/site")
	ap.add_argument("--radio", default=BOARD, choices=(BOARD, "rt6d"))
	ap.add_argument("--out", default=None, help="build/pages, build/pages-rt6d for the RT-6D")
	a = ap.parse_args()
	rt6d = a.radio == "rt6d"
	a.out = a.out or ("build/pages-rt6d" if rt6d else "build/pages")
	if rt6d:
		SHORT = SHORT_RT6D
	if os.path.exists(a.out):
		shutil.rmtree(a.out)
	os.makedirs(a.out)
	for d in ("static", "data", "firmware"):
		src = os.path.join(a.site, d)
		if os.path.isdir(src):
			shutil.copytree(src, os.path.join(a.out, d))
	if not rt6d and not os.path.isdir(os.path.join(a.out, "firmware")):
		raise SystemExit("no firmware/ in %s: build the site with --firmware" % a.site)

	data = os.path.join(a.out, "data")
	r = load(os.path.join(data, "radios.json"))
	if rt6d:
		# a radio with no RadioFoundry board: its entries come from our file, not from boards/
		extra = load(RT6D)
		r["radios"] = [extra["radio"]]
		fb = load(os.path.join(data, "flash-boards.json"))
		fb["boards"][extra["board"]["id"]] = extra["board"]
		save(os.path.join(data, "flash-boards.json"), fb)
	else:
		r["radios"] = [x for x in r["radios"] if x["id"] == BOARD]
	r["planned"] = []
	save(os.path.join(data, "radios.json"), r)
	v = load(os.path.join(data, "variants.json"))
	v["variants"] = [x for x in v["variants"] if x["id"] == VARIANT]
	if not v["variants"]:
		raise SystemExit("no %s variant in variants.json" % VARIANT)
	save(os.path.join(data, "variants.json"), v)
	rel = load(os.path.join(data, "releases.json"))
	rel["releases"] = [x for x in rel["releases"] if x["board"] == BOARD and not rt6d]
	if not rel["releases"] and not rt6d:
		raise SystemExit("no %s release in releases.json" % BOARD)
	save(os.path.join(data, "releases.json"), rel)
	s = load(os.path.join(data, "site.json"))
	s["repo"] = REPO
	s["languages"] = [l for l in s["languages"] if (l["code"] if isinstance(l, dict) else l) == LANG]
	s["reports"] = {"sentry_dsn": ""}
	s["compact"] = True			# app.js: the four tasks a player needs, no developer folds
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
	h = compact(h)
	h = other_link(h, a.radio)
	if "facebook.com" in h:
		raise SystemExit("a Facebook link is left in the page")
	os.makedirs(os.path.join(a.out, "flash"))
	with open(os.path.join(a.out, "flash", "index.html"), "w", encoding="utf-8") as f:
		f.write(h)
	with open(os.path.join(a.out, "index.html"), "w") as f:
		f.write('<!doctype html><meta charset="utf-8"><title>%s</title><meta http-equiv="refresh" content="0; url=flash/">'
			'<a href="flash/">%s</a>\n' % (NAME, NAME))
	# our stylesheet and icon from the source, so a change shows without building the whole site again
	here = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "site", "static")
	shutil.copy(os.path.join(here, "css", "apreslebip.css"), os.path.join(a.out, "static", "css", "apreslebip.css"))
	shutil.copy(os.path.join(here, "img", "fielddm.svg"), os.path.join(a.out, "static", "img", "fielddm.svg"))
	open(os.path.join(a.out, ".nojekyll"), "w").close()
	shutil.copy(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "LICENSE"), os.path.join(a.out, "LICENSE.txt"))
	if not rt6d:
		# the RT-6D page lives in rt6d/ of the same site: built here so the whole site goes out in one piece
		subprocess.run([sys.executable, os.path.abspath(__file__), "--site", a.site, "--radio", "rt6d",
				"--out", os.path.join(a.out, "rt6d")], check=True)
	print("pages: %s" % a.out)


if __name__ == "__main__":
	main()
