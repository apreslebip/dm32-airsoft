#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 Après le bip
"""Measures a screen of the web simulator as Chrome lays it out, without a browser window: every element of the screen
(box, font, colors, border, padding) and every run of text (where it starts, its font, its color), in pixels from the
screen's top left. What a screen ported to the firmware is laid out from.

    tools/apreslebip_measure.py --sim ../index.html '{"v": "apps", "sel": 2}' [--png OUT.png]

The state is merged into the simulator's S (as tools/apreslebip_check.py does; "T-<ms>" is that long before the
frozen clock). --png also saves the screen as Chrome draws it.
"""
import argparse
import json
import os
import subprocess
import sys
import tempfile
import urllib.parse

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from apreslebip_check import CHROME, ref_page  # noqa: E402

PROBE = r"""<script>addEventListener('load',()=>setTimeout(async()=>{await document.fonts.ready;
const scr=document.querySelector('#simscr'),R=scr.getBoundingClientRect(),f=v=>Math.round(v*1000)/1000,out=[];
const walk=(el,d)=>{for(const c of el.children){const r=c.getBoundingClientRect(),cs=getComputedStyle(c);
out.push('  '.repeat(d)+c.tagName+'.'+String(c.className).trim().replace(/ +/g,'.')+' '+[f(r.left-R.left),f(r.top-R.top),f(r.width),f(r.height)].join(',')+
' font='+cs.fontSize+'/'+cs.fontWeight+' lh='+cs.lineHeight+' color='+cs.color+(cs.backgroundColor!=='rgba(0, 0, 0, 0)'?' bg='+cs.backgroundColor:'')+
(cs.borderTopWidth!=='0px'||cs.borderLeftWidth!=='0px'?' border='+cs.borderTopWidth+'/'+cs.borderRightWidth+'/'+cs.borderBottomWidth+'/'+cs.borderLeftWidth+' '+cs.borderTopColor+' radius='+cs.borderTopLeftRadius:'')+
(cs.boxShadow!=='none'?' shadow='+cs.boxShadow:'')+(cs.padding!=='0px'?' pad='+cs.padding:'')+(cs.letterSpacing!=='normal'?' ls='+cs.letterSpacing:'')+
(cs.textAlign!=='start'?' align='+cs.textAlign:'')+(cs.display!=='block'?' display='+cs.display:'')+(cs.visibility!=='visible'?' HIDDEN':''));walk(c,d+1)}};
walk(scr,0);const tw=document.createTreeWalker(scr,NodeFilter.SHOW_TEXT);let n;while(n=tw.nextNode()){if(!n.textContent.trim())continue;
const rg=document.createRange();rg.selectNodeContents(n);const cs=getComputedStyle(n.parentElement);for(const r of rg.getClientRects())
out.push('TEXT '+JSON.stringify(n.textContent)+' x='+f(r.left-R.left)+' top='+f(r.top-R.top)+' w='+f(r.width)+' h='+f(r.height)+' font='+cs.fontSize+'/'+cs.fontWeight+' color='+cs.color)}
const p=document.createElement('pre');p.id='abm';p.textContent=out.join('\n');document.body.appendChild(p)},300))</script>"""


def main():
	ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
	ap.add_argument("--sim", required=True)
	ap.add_argument("state", help="the simulator's state, JSON")
	ap.add_argument("--png", help="save the screen as Chrome draws it")
	ap.add_argument("--chrome", default=CHROME)
	a = ap.parse_args()
	d = tempfile.mkdtemp()
	page = os.path.join(d, "ref.html")
	ref_page(a.sim, page)
	s = open(page, encoding="utf-8").read().replace("</body>", PROBE + "</body>", 1)
	open(page, "w", encoding="utf-8").write(s)
	url = "file://" + page + "#ref=" + urllib.parse.quote(json.dumps(json.loads(a.state)))
	base = [a.chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--force-device-scale-factor=1",
		"--window-size=220,310", "--virtual-time-budget=8000"]
	dom = subprocess.run(base + ["--dump-dom", url], check=True, capture_output=True, text=True).stdout
	i, j = dom.find('<pre id="abm">'), dom.find("</pre>", dom.find('<pre id="abm">'))
	if i < 0:
		sys.exit("the measure did not run (is the state valid?)")
	import html
	print(html.unescape(dom[i + len('<pre id="abm">'):j]))
	if a.png:
		subprocess.run(base + ["--screenshot=" + a.png, url], check=True, capture_output=True)


if __name__ == "__main__":
	main()
