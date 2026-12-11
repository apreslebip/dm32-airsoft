// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The Radtel backend's pages (radtelui.js) against a small stand-in for the DOM and the simulated radio (fakeradtel.js):
// the backup is saved as a backup bundle and is required before the install, a backup without the calibration stops the
// install until the user accepts it, the install writes the image picked, and the original firmware goes back from the
// vendor update tool. Run with site/tests/run.sh.

import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";

class El {
	constructor(tag) { Object.assign(this, { tagName: tag.toUpperCase(), children: [], attrs: {}, listeners: {}, className: "", dataset: {}, style: {}, isConnected: true }); }
	append(...cs) { for (const c of cs) this.children.push(c instanceof El ? c : { text: String(c) }); }
	appendChild(c) { this.append(c); return c; }
	replaceChildren(...cs) { this.children = []; this.append(...cs); }
	setAttribute(k, v) { this.attrs[k] = v; }
	setAttributeNS(ns, k, v) { this.attrs[k] = v; }
	addEventListener(ev, f) { (this.listeners[ev] ||= []).push(f); }
	click() {}
	remove() {}
	get textContent() { return this.children.map((c) => (c instanceof El ? c.textContent : c.text)).join(""); }
	set textContent(v) { this.children = [{ text: String(v) }]; }
	get firstChild() { return this.children[0]; }
}
const strings = readFileSync(fileURLToPath(new URL("../i18n/en.json", import.meta.url)), "utf8");
globalThis.Node = El;
globalThis.document = { createElement: (t) => new El(t), createElementNS: (ns, t) => new El(t), body: new El("body"),
	getElementById: (id) => (id === "i18n" ? { textContent: strings } : null) };
const downloads = [];
globalThis.URL.createObjectURL = (blob) => { downloads.push(blob); return "blob:test"; };
globalThis.URL.revokeObjectURL = () => {};

const ui = await import("../static/js/flasher/radtelui.js");
const R = await import("../static/js/flasher/radtel.js");
const { FakeRadtel } = await import("../static/js/flasher/fakeradtel.js");
const { equal } = await import("../static/js/flasher/bytes.js");
const { openBundle } = await import("../static/js/flasher/backup.js");
const { backendOf } = await import("../static/js/flasher/backends.js");

const DECL = JSON.parse(readFileSync(fileURLToPath(new URL("../../tools/apreslebip_rt6d.json", import.meta.url)), "utf8"));
const RADIO = DECL.radio, BOARD = DECL.board;
const FB = { boards: { [BOARD.id]: BOARD } };
const L = R.layout(BOARD);
const sleep = (ms) => new Promise((r) => setTimeout(r, ms));

function app(n = 20 * 1024, base = L.appBase) {
	const img = new Uint8Array(n);
	for (let i = 64; i < n; i++) img[i] = (i * 5) & 0xFF;
	const dv = new DataView(img.buffer);
	dv.setUint32(0, L.ramEnd, true);
	for (let i = 1; i < 16; i++) dv.setUint32(i * 4, (base + 0x300) | 1, true);
	return img;
}

function page(task, fake, extra = {}) {
	const fwd = [];
	const S = { radio: RADIO, task, sim: true, fakeRadtel: fake, forward: (b) => fwd.push(b), ...extra };
	const done = { next: 0, flashes: [], finished: [] };
	ui.init({ S, fb: () => FB, next: () => { done.next++; }, reset() {}, errorText: (e) => String(e?.message || e),
		flashStarted: (w) => { done.flashes.push(w); return w; }, flashFinished: async (s, e) => { done.finished.push(e || null); }, flashMark: () => {} });
	return { S, fwd, done, last: () => fwd.at(-1) };
}
const buttons = (x) => [x].flat().filter(Boolean);
const press = async (btn, wait = 50) => { for (const f of btn.listeners.click || []) await f({ preventDefault() {} }); await sleep(wait); };
const labelled = (p, text) => buttons(p.last()).find((b) => b.textContent === text);
const find = (e, pred) => {
	if (e instanceof El && pred(e)) return e;
	for (const c of e?.children || []) { const f = c instanceof El && find(c, pred); if (f) return f; }
	return null;
};
async function pick(box, name, data) {
	const input = find(box, (e) => e.tagName === "INPUT" && e.attrs.type === "file");
	input.files = [{ name, arrayBuffer: async () => data.buffer.slice(data.byteOffset, data.byteOffset + data.length) }];
	for (const f of input.listeners.change || []) await f();
	await sleep(20);
}
// waits until the forward bar shows a button with this text
async function until(p, text, ms = 15000) {
	const end = Date.now() + ms;
	while (!labelled(p, text) && Date.now() < end) await sleep(20);
	return labelled(p, text);
}

test("the backend: its steps and what it offers", () => {
	const b = backendOf(RADIO);
	assert.equal(b.id, "radtel-update");
	assert.deepEqual(b.steps("install", {}), ["radio", "rt_backup", "rt_image", "rt_write", "rt_done"]);
	assert.deepEqual(b.steps("restore", {}), ["rt_stock", "rt_write", "rt_done"]);
	assert.ok(b.available(RADIO, FB, "install") && b.available(RADIO, FB, "backup"));
	assert.equal(b.available(RADIO, { boards: {} }, "install"), false);
	assert.ok(b.vendorRestore && b.compactBackup);
});

test("install: backup saved as a bundle, then the image picked is written; nothing goes without the backup", async () => {
	const fake = new FakeRadtel(BOARD);
	const p = page("install", fake);
	downloads.length = 0;
	// the write step refuses before any backup
	assert.match(ui.writeView().textContent, /Back up the radio first/);
	const box = ui.backupView();
	assert.equal(labelled(p, "Continue"), undefined);
	await press(labelled(p, "Back Up Now"));
	assert.ok(await until(p, "Continue"), "Continue once the backup is saved");
	assert.match(box.textContent, /saved in your downloads/);
	assert.match(box.textContent, /includes the radio’s calibration/);
	assert.equal(downloads.length, 1);
	const bundle = await openBundle(new Uint8Array(await downloads[0].arrayBuffer()));
	assert.equal(bundle.meta.radio.board, "rt6d");
	assert.equal(bundle.meta.radtel.calibration, true);
	assert.equal(bundle.parts.get("radtel-cps").complete, true);
	assert.equal(bundle.parts.get("calibration").data.length, 16 * 1024);
	assert.equal(bundle.parts.get("calibration").data[0], 0x9A);
	assert.deepEqual(fake.forbidden, []);
	// the image: refused when it isn't for this radio, then a good one
	const img = app();
	const ibox = ui.imageView();
	p.S.rt.image = null;
	await pick(ibox, "other.bin", app(4096, 0x08000000));
	assert.match(ibox.textContent, /can’t be installed/);
	assert.ok("disabled" in labelled(p, "Continue").attrs);
	await pick(ibox, "fw.bin", img);
	assert.match(ibox.textContent, /made for this radio/);
	assert.ok(!("disabled" in labelled(p, "Continue").attrs));
	// the write: update mode, every frame
	const wbox = ui.writeView();
	await press(labelled(p, "Install"));
	assert.ok(await until(p, "Continue"), wbox.textContent);
	assert.match(wbox.textContent, /installation is complete/);
	assert.ok(equal(fake.app, R.padImage(L, img)));
	assert.equal(fake.state, "update");
	assert.deepEqual(fake.forbidden, []);
	assert.equal(p.done.flashes.at(-1).task, "install");
	assert.deepEqual(p.done.finished.at(-1), null);
});

test("backup: a radio that doesn't send its calibration; the install waits for the user's agreement", async () => {
	const fake = new FakeRadtel(BOARD, { rawBlocks: "silent" });
	const p = page("install", fake);
	const box = ui.backupView();
	await press(labelled(p, "Back Up Now"));
	await until(p, "Back Up Again", 20000);
	assert.ok(p.S.rt.backup, box.textContent);
	assert.equal(p.S.rt.backup.calibration, false);
	assert.match(box.textContent, /didn’t send its calibration/);
	assert.equal(labelled(p, "Continue"), undefined, "no Continue without the calibration");
	const box2 = ui.backupView();
	const check = find(box2, (e) => e.tagName === "INPUT" && e.attrs.type === "checkbox");
	for (const f of check.listeners.change || []) f({ target: { checked: true } });
	assert.ok(labelled(p, "Continue"), "Continue once the user accepts");
});

test("backup task: the file is saved, Finish ends", async () => {
	const fake = new FakeRadtel(BOARD);
	const p = page("backup", fake);
	ui.backupView();
	assert.equal(find(ui.backupView(), (e) => e.tagName === "INPUT" && e.attrs.type === "file"), null, "no backup file to pick outside the install");
	await press(labelled(p, "Back Up Now"));
	assert.ok(await until(p, "Finish"));
});

test("install: a backup file of this radio taken before stands in for a new backup; another radio's is refused", async () => {
	const fake = new FakeRadtel(BOARD);
	downloads.length = 0;
	const first = page("backup", fake);
	ui.backupView();
	await press(labelled(first, "Back Up Now"));
	await until(first, "Finish");
	const zip = new Uint8Array(await downloads[0].arrayBuffer());
	const p = page("install", new FakeRadtel(BOARD, { state: "update" }));
	const box = ui.backupView();
	await pick(box, "RT6DPRO_Backup.zip", zip);
	assert.match(box.textContent, /uses the backup RT6DPRO_Backup.zip/);
	assert.equal(p.S.rt.backup.calibration, true);
	assert.ok(labelled(p, "Continue"));
	const q = page("install", fake);
	const box2 = ui.backupView();
	await pick(box2, "x.zip", new Uint8Array([1, 2, 3]));
	assert.match(box2.textContent, /can’t be used/);
	assert.equal(q.S.rt.backup, null);
});

test("original firmware: taken from the update tool's file and written back", async () => {
	const img = app(50 * 1024);
	const rec = (type, at, data) => {
		const b = [data.length, (at >> 8) & 0xFF, at & 0xFF, type, ...data];
		b.push((0x100 - (b.reduce((a, x) => a + x, 0) & 0xFF)) & 0xFF);
		return ":" + b.map((x) => x.toString(16).toUpperCase().padStart(2, "0")).join("");
	};
	let text = ":020000040800F2\r\n";
	for (let o = 0; o < img.length; o += 16) {
		const a = L.appBase + o;
		if (o && (a & 0xFFFF) === 0) text += rec(4, 0, [0x08, a >>> 16 & 0xFF]) + "\r\n";
		text += rec(0, a & 0xFFFF, [...img.subarray(o, o + 16)]) + "\r\n";
	}
	text += ":00000001FF\r\n";
	const exe = new Uint8Array(1000 + text.length * 2 + 10);
	for (let i = 0; i < text.length; i++) exe[1000 + i * 2] = text.charCodeAt(i);
	const fake = new FakeRadtel(BOARD);
	const p = page("restore", fake);
	const box = ui.stockView();
	await pick(box, "Radtel_6D_Update V2.09_260609 2.exe", exe);
	assert.match(box.textContent, /found the original firmware in the update program/);
	const wbox = ui.writeView();
	assert.doesNotMatch(wbox.textContent, /Back up the radio first/, "the restore needs no backup");
	await press(labelled(p, "Install"));
	assert.ok(await until(p, "Continue"), wbox.textContent);
	assert.match(wbox.textContent, /original firmware is back/);
	assert.ok(equal(fake.app.subarray(0, img.length), img));
	assert.ok(fake.app.subarray(img.length).every((b) => b === 0));
	assert.equal(p.done.flashes.at(-1).task, "restore");
});

test("write: a radio not in update mode stops with what to do; nothing written", async () => {
	const fake = new FakeRadtel(BOARD);
	const p = page("install", fake, { rt: { backup: { name: "b.zip", calibration: true }, image: { image: app(), used: app().length, from: "bin", name: "fw.bin", check: R.checkImage(L, app()) }, log: { add() {}, el: new El("pre") } } });
	fake.powerOn = () => { fake.state = "normal"; };	// the user switched it on without PTT
	const wbox = ui.writeView();
	p.S.rt.stream = null;
	const go = labelled(p, "Install");
	const w = R.UpdateWriter.prototype.connect;
	R.UpdateWriter.prototype.connect = function (o) { this.wait = 300; return w.call(this, o); };
	try {
		await press(go);
		await until(p, "Install", 5000);
	} finally {
		R.UpdateWriter.prototype.connect = w;
	}
	assert.match(wbox.textContent, /isn’t in update mode/);
	assert.equal(fake.frames, 0);
});
