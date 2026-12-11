// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The pages of the Radtel backend (backends.js id "radtel-update", protocols in radtel.js): back up the radio over the
// vendor CPS read protocol, install any application image through the vendor update mode, and put the stock
// application back from the vendor update tool. The radio needs no RadioFoundry board: the image is the user's own file,
// checked against the radio's layout (flash-boards.json `radtel`). docs/dev/web-flasher.md "Radio access backends".
//
//   install   radio, rt_backup (required: a backup now, or a backup file of this radio), rt_image, rt_write, rt_done
//   backup    radio, rt_backup
//   restore   rt_stock (the vendor update tool or its HEX), rt_write, rt_done (the page's "original firmware" card)
//   restart   radio, rt_restart (a radio left in update mode)
//
// Nothing is read back after a write: the update mode has no read, and the image may be any firmware. The CPS session
// sends only the enter frame, reads and the leave frame: there is no write frame in radtel.js.

import { h, t, tOr, notice, button, panel, progressBar, logBox, download, readFile } from "./dom.js?v=fac9657d00";
import { register } from "./backends.js?v=fac9657d00";
import { serialSupported, SerialStream } from "./link.js?v=fac9657d00";
import { radioPicture, holdKeys } from "./radiotop.js?v=fac9657d00";
import { errorNotice } from "../report.js?v=fac9657d00";
import * as diag from "../diag.js?v=fac9657d00";
import { makeBundle, bundleName, openBundle } from "./backup.js?v=fac9657d00";
import { sha256 } from "./bytes.js?v=fac9657d00";
import { RadtelError, BAUD, BLOCK, layout, blockList, checkImage, stockImage, CpsReader, readBackup, UpdateWriter } from "./radtel.js?v=fac9657d00";
import { FakeRadtel } from "./fakeradtel.js?v=fac9657d00";

export const BACKEND = "radtel-update";
export const INSTALL = ["radio", "rt_backup", "rt_image", "rt_write", "rt_done"];
export const BACKUP = ["radio", "rt_backup"];
export const RESTORE = ["rt_stock", "rt_write", "rt_done"];
export const RESTART = ["radio", "rt_restart"];
export const CPS_PART = "radtel-cps", CAL_PART = "calibration";

let ctx = null;		// from app.js: {S, next, render, reset, fb, flashStarted, flashFinished, flashMark, errorText, dropSerial}
const S = () => ctx.S;
const board = () => ctx.fb().boards[S().radio.flash.board];
const L = () => layout(board());
const errText = (e) => (ctx.errorText ? ctx.errorText(e) : String(e?.message || e));
const fill = (el, ...parts) => el.replaceChildren(...parts.filter(Boolean));
const kb = (n) => `${Math.round(n / 1024)} KB`;
const hex8 = (n) => "0x" + (n >>> 0).toString(16).toUpperCase().padStart(8, "0");
const kv = (rows) => h("dl", { class: "kv-list" }, rows.filter(Boolean).flatMap(([k, v]) => [h("dt", {}, k), h("dd", {}, v)]));

export function init(context) {
	ctx = context;
}

// This backend's state for the visit: the port, the backup, the image to write
function session() {
	return (S().rt ||= { port: null, stream: null, backup: null, image: null, log: logBox(), calOverride: false });
}

export async function release() {
	const a = S()?.rt;
	if (!a?.stream) return;
	try { await a.stream.close(); } catch (e) { /* gone */ }
	a.stream = null;
}

// The practice radio (fakeradtel.js): made once per visit, so a backup then a write meet the same radio
const simRadio = () => (S().fakeRadtel ||= new FakeRadtel(board(), { bootMs: 300 }));

// The port, opened at 115200. The radio's USB ids are not known yet (hardware-rt6d.md 3), so the chooser lists every
// port. No send check: it writes 8 KB of FF bytes, and how this radio's CPS and update mode take stray bytes is not
// known. ptt: the update mode is next (the practice radio is switched on that way)
async function openPort({ cps = false, ptt = false } = {}) {
	const a = session();
	if (S().sim) {
		const r = simRadio();
		r.powerOn(ptt);
		return (a.stream = r.stream);
	}
	if (a.stream && !a.stream.lost) return a.stream;
	if (!serialSupported()) throw new Error(t("flash.err.no_serial"));
	// a radio switched off and on can take its USB port with it: the port granted before is opened again, without a chooser
	a.port ||= await navigator.serial.requestPort({});
	a.stream = await SerialStream.open(a.port, BAUD, { sendCheck: false });
	// the vendor CPS turns DTR on before it opens the port (hardware-rt6d-cps.md 1)
	if (cps) try { await a.port.setSignals?.({ dataTerminalReady: true }); } catch (e) { diag.note("radtel dtr", { error: String(e?.message || e) }); }
	return a.stream;
}

function withPicture(steps) {
	const pic = radioPicture(S().radio, { keys: holdKeys(S().radio) });
	return pic ? h("div", { class: "radio-grid" }, steps, pic) : steps;
}

// ---------------------------------------------------------------------------------------------------------------
// backup: the CPS read session, saved as a backup bundle

// The bundle's parts and the backup.json additions from readBackup's result. calibration.bin: the extra blocks from
// block 0 (blocks 0-15 hold the calibration and its copy, hardware-rt6d.md 7), complete when every calibration block
// (calBlocks) was read
export function backupParts(res, lay, calBlocks) {
	const cal = blockList(calBlocks);
	const calTop = Math.max(...blockList(lay.extraBlocks), ...cal) + 1;
	const calData = res.image.slice(0, calTop * BLOCK);
	const calRead = cal.every((b) => res.read.has(b));
	const parts = [{ file: "cps-memory.bin", what: CPS_PART, addr: 0, data: res.image, complete: res.cps.every((b) => res.read.has(b)) }];
	if (res.extra.read.length) parts.push({ file: "calibration.bin", what: CAL_PART, addr: 0, data: calData, complete: calRead });
	const ranges = (list) => {
		const out = [];
		for (const b of [...list].sort((x, y) => x - y)) {
			const last = out.at(-1);
			if (last && last[1] === b - 1) last[1] = b; else out.push([b, b]);
		}
		return out.map(([x, y]) => (x === y ? `${x}` : `${x}-${y}`)).join(", ");
	};
	const meta = { radtel: { block_size: BLOCK, blocks_read: ranges(res.read), unread_blocks_are: "FF in cps-memory.bin",
		calibration: calRead, calibration_blocks: ranges(cal), extra_failed: res.extra.failed, extra_stopped: res.extra.stopped } };
	return { parts, meta, calRead };
}

export function backupView() {
	const a = session();
	const box = h("div", { class: "flasher" });
	const bar = progressBar();
	const status = h("div");
	const install = S().task === "install";
	let abort = null;
	const draw = () => {
		const b = a.backup;
		const calBad = b && !b.calibration;
		fill(box, panel(t("flash.rt.backup.title"),
			h("p", {}, t(install ? "flash.rt.backup.lead_install" : "flash.rt.backup.lead")),
			h("ol", { class: "steps" }, h("li", {}, t("flash.rt.backup.step_on")), h("li", {}, t("flash.rt.backup.step_cable")),
				h("li", {}, t("flash.rt.backup.step_go"))),
			b ? notice(t(b.from === "file" ? "flash.rt.backup.have_file" : "flash.rt.backup.saved", { file: b.name }), "ok") : null,
			b && !calBad ? notice(t("flash.rt.backup.cal_ok"), "ok") : null,
			calBad ? notice(t("flash.rt.backup.cal_missing"), "bad") : null,
			calBad && install ? h("label", { class: "toggle" }, h("input", { type: "checkbox", checked: a.calOverride,
				onchange: (e) => { a.calOverride = e.target.checked; draw(); } }), h("span", {}, h("b", {}, t("flash.rt.backup.cal_override")))) : null,
			install && !b ? h("p", { class: "small" }, t("flash.rt.backup.file_lead"), " ",
				h("label", { class: "file-pick" }, h("span", {}, t("flash.rt.backup.file_pick")), filePick())) : null,
			bar.el, status, a.log.el));
		const ready = b && (b.calibration || a.calOverride);
		S().forward(abort ? button(t("flash.rt.stop"), () => abort.abort(), { danger: true })
			: install && ready ? [button(t("flash.rt.backup.again"), go, { quiet: true }), button(t("flash.rt.continue"), () => ctx.next(), { primary: true })]
			: !install && b ? button(t("flash.nav.finish"), () => ctx.reset(), { primary: true })
			: button(t(b ? "flash.rt.backup.again" : "flash.rt.backup.go"), go, { primary: true }));
	};
	// A backup file of this radio taken before (a radio that already runs another firmware no longer answers the CPS read)
	function filePick() {
		const input = h("input", { type: "file", accept: ".zip" });
		input.addEventListener("change", async () => {
			const f = await readFile(input);
			if (!f) return;
			try {
				const { meta, parts } = await openBundle(f.data);
				if (meta.radio?.board !== board().id || !parts.has(CPS_PART)) throw new RadtelError(t("flash.rt.backup.file_other", { radio: S().radio.name }));
				a.backup = { name: f.name, from: "file", calibration: !!meta.radtel?.calibration && !!parts.get(CAL_PART)?.complete, size: f.data.length };
				diag.note("radtel backup file", { size: f.data.length, calibration: a.backup.calibration });
				fill(status);
			} catch (e) {
				a.backup = null;
				fill(status, notice(t("flash.rt.backup.file_bad", { why: errText(e) }), "bad"));
			}
			draw();
		});
		return input;
	}
	async function go() {
		abort = new AbortController();
		a.backup = null;
		fill(status, notice(t("flash.rt.backup.reading"), "info"));
		draw();
		const lay = L();
		const started = ctx.flashStarted?.({ task: "backup", source: "radtel-cps", radio: board().id, firmware: "stock" });
		try {
			await release();
			await ctx.dropSerial?.();
			const stream = await openPort({ cps: true });
			const reader = new CpsReader(stream, { log: (l) => a.log.add(l) });
			const res = await readBackup(reader, lay, { signal: abort.signal, onBlock: (i, n) => bar.set(i, n, t("flash.rt.backup.blocks", { i, n })) });
			const { parts, meta, calRead } = backupParts(res, lay, board().radtel.calibration_blocks || []);
			const all = { radio: { board: board().id, name: S().radio.name, model: S().radio.model }, firmware_now: { kind: "stock" }, ...meta,
				notes: "Read over the vendor CPS read protocol (docs/spec/hardware-rt6d-cps.md): no write was sent." };
			const zipped = await makeBundle(all, parts, S().data?.site || {});
			const name = bundleName(all);
			download(name, zipped, "application/zip");
			a.backup = { name, from: "radio", calibration: calRead, size: zipped.length, sha256: await sha256(zipped) };
			diag.note("radtel backup", { blocks: res.read.size, calibration: calRead, extra_failed: res.extra.failed.length, stopped: res.extra.stopped || "" });
			await ctx.flashFinished?.(started);
			fill(status, res.extra.failed.length ? notice(t("flash.rt.backup.extra_failed", { n: res.extra.failed.length }), "info") : null);
		} catch (e) {
			await ctx.flashFinished?.(started, e);
			diag.note("radtel backup failed", { error: errText(e) });
			fill(status, errorNotice(e instanceof RadtelError ? t(e.code === "no_cps" ? "flash.rt.backup.no_answer" : "flash.rt.backup.failed", { why: e.message }) : errText(e)));
		}
		abort = null;
		await release();
		draw();
	}
	draw();
	return box;
}

// ---------------------------------------------------------------------------------------------------------------
// the image: the user's own file for the install, the stock application for the restore

function imageRows(img) {
	const lay = L();
	return kv([[t("flash.rt.image.file"), img.name], [t("flash.rt.image.size"), `${kb(img.used)} / ${kb(lay.imageSize)}`],
		[t("flash.rt.image.where"), `${hex8(lay.appBase)}..${hex8(lay.appBase + lay.imageSize)}`],
		[t("flash.rt.image.reset"), hex8(img.check.reset)], img.sha256 ? [t("flash.rt.image.sha"), h("code", {}, img.sha256.slice(0, 16))] : null]);
}

function pickStep({ title, lead, accept, pickLabel, load }) {
	const a = session();
	const box = h("div", { class: "flasher" });
	const status = h("div");
	const input = h("input", { type: "file", accept });
	input.addEventListener("change", async () => {
		const f = await readFile(input);
		if (!f) return;
		try {
			a.image = { ...load(f), name: f.name, sha256: await sha256(f.data) };
			diag.note("radtel image", { from: a.image.from, used: a.image.used, reset: hex8(a.image.check.reset) });
			fill(status);
		} catch (e) {
			a.image = null;
			fill(status, notice(t("flash.rt.image.bad", { why: errText(e) }), "bad"));
		}
		draw();
	});
	const draw = () => {
		const img = a.image;
		fill(box, panel(title, h("p", {}, lead), h("label", { class: "file-pick" }, h("span", {}, pickLabel), input),
			img ? notice(t(img.from === "tool" ? "flash.rt.stock.found_tool" : img.from === "hex" ? "flash.rt.stock.found_hex" : "flash.rt.image.ok"), "ok") : null,
			img ? imageRows(img) : null, status));
		S().forward(button(t("flash.rt.continue"), () => ctx.next(), { primary: true, disabled: !img }));
	};
	draw();
	return box;
}

export function imageView() {
	const a = session();
	if (a.image?.from && a.image.from !== "bin") a.image = null;	// the stock application picked for a restore is not this
	if (S().sim && !a.image) a.image = practiceImage();
	return pickStep({ title: t("flash.rt.image.title"), lead: t("flash.rt.image.lead"), accept: ".bin", pickLabel: t("flash.rt.image.pick"),
		load: (f) => ({ image: f.data, used: f.data.length, from: "bin", check: checkImage(L(), f.data) }) });
}

export function stockView() {
	const a = session();
	if (a.image?.from === "bin") a.image = null;
	return pickStep({ title: t("flash.rt.stock.title"), lead: t("flash.rt.stock.lead", { file: board().radtel.stock_hex || "" }), accept: ".exe,.hex",
		pickLabel: t("flash.rt.stock.pick"), load: (f) => stockImage(L(), f.data) });
}

// A practice image: a vector table for the radio, then a pattern
function practiceImage() {
	const lay = L();
	const img = new Uint8Array(64 * 1024);
	for (let i = 64; i < img.length; i++) img[i] = (i * 13) & 0xFF;
	const dv = new DataView(img.buffer);
	dv.setUint32(0, lay.ramEnd, true);
	for (let i = 1; i < 16; i++) dv.setUint32(i * 4, (lay.appBase + 0x200 + i * 4) | 1, true);
	return { image: img, used: img.length, from: "bin", name: "practice.bin", check: checkImage(lay, img) };
}

// ---------------------------------------------------------------------------------------------------------------
// the write: update mode, connect, the frames

export function writeView() {
	const a = session();
	const restore = S().task === "restore";
	const img = a.image;
	const box = h("div", { class: "flasher" });
	if (!restore && !a.backup) return panel(t("flash.rt.write.title"), notice(t("flash.rt.write.no_backup"), "bad"));
	if (!img) return panel(t("flash.rt.write.title"), notice(t("flash.rt.write.no_image"), "bad"));
	const bar = progressBar();
	const status = h("div");
	let abort = null, written = false;
	const lay = L();
	const draw = () => {
		fill(box, panel(t(restore ? "flash.rt.write.title_stock" : "flash.rt.write.title"),
			imageRows(img),
			h("p", {}, t("flash.rt.write.lead")),
			withPicture(h("ol", { class: "steps" }, ...S().radio.flash.bootloader.map((x) => h("li", {}, tOr("flash.bootloader." + x, x))), h("li", {}, t("flash.rt.write.step_go")))),
			h("p", { class: "small muted" }, t("flash.rt.write.sign_unknown")),
			bar.el, status, a.log.el));
		S().forward(abort ? button(t("flash.rt.stop"), () => abort.abort(), { danger: true })
			: written ? button(t("flash.rt.continue"), () => ctx.next(), { primary: true })
			: button(t("flash.rt.write.go"), go, { primary: true }));
	};
	async function go() {
		abort = new AbortController();
		fill(status, notice(t("flash.rt.write.waiting"), "info"));
		draw();
		let started = null;
		try {
			// checked again just before the first byte: what is sent is what was checked
			checkImage(lay, img.image.subarray(0, img.used));
			await release();
			await ctx.dropSerial?.();
			const stream = await openPort({ ptt: true });
			const w = new UpdateWriter(stream, { log: (l) => a.log.add(l), pause: S().sim ? 2 : undefined });
			await w.connect({ signal: abort.signal });
			fill(status, notice(t("flash.rt.write.writing", { n: lay.frames }), "info"));
			started = ctx.flashStarted?.({ task: restore ? "restore" : "install", source: restore ? "stock" : "own", radio: board().id,
				firmware: restore ? "stock" : img.name, variant: "" });
			let first = true;
			const r = await w.write(lay, img.image.subarray(0, Math.max(img.used, 64)), { signal: abort.signal, onFrame: (i, n) => {
				if (first) { first = false; ctx.flashMark?.(started, "first_byte"); }
				bar.set(i, n, t("flash.rt.write.frames", { i, n }));
			} });
			ctx.flashMark?.(started, "last_byte");
			await ctx.flashFinished?.(started);
			a.log.add(`last answer: ${r.last === null ? "none" : "0x" + r.last.toString(16)}`);
			written = true;
			fill(status, notice(t(restore ? "flash.rt.write.done_stock" : "flash.rt.write.done"), "ok"));
		} catch (e) {
			if (started) await ctx.flashFinished?.(started, e);
			diag.note("radtel write failed", { error: errText(e) });
			fill(status, errorNotice(e instanceof RadtelError ? t(e.code === "no_update_mode" ? "flash.rt.write.no_answer" : "flash.rt.write.failed", { why: e.message }) : errText(e)));
		}
		abort = null;
		await release();
		draw();
	}
	draw();
	return box;
}

export function doneView() {
	const restore = S().task === "restore";
	S().forward(button(t("flash.nav.finish"), () => ctx.reset(), { primary: true }));
	return h("div", { class: "flasher" }, panel(t("flash.rt.done.title"),
		h("p", {}, t(restore ? "flash.rt.done.text_stock" : "flash.rt.done.text")),
		h("p", { class: "small muted" }, t("flash.rt.done.unchecked"))));
}

export function restartView() {
	S().forward(button(t("flash.nav.finish"), () => ctx.reset(), { primary: true }));
	return h("div", { class: "flasher" }, panel(t("flash.rt.restart.title"), h("p", {}, t("flash.rt.restart.text"))));
}

// ---------------------------------------------------------------------------------------------------------------

const LABELS = { rt_backup: "rt_backup", rt_image: "rt_image", rt_write: "rt_write", rt_done: "rt_done", rt_stock: "rt_stock", rt_restart: "rt_restart" };
register({
	id: BACKEND,
	available: (radio, fbd, tk) => (tk === "install" || tk === "backup") && !!fbd.boards[radio.flash.board]?.radtel,
	steps: (tk) => ({ install: INSTALL, backup: BACKUP, restore: RESTORE, restart: RESTART })[tk] || null,
	stepLabel: (step) => LABELS[step] || step,
	views: { rt_backup: backupView, rt_image: imageView, rt_stock: stockView, rt_write: writeView, rt_done: doneView, rt_restart: restartView },
	recovery: { first: "fix", stock: "restore", reach: null, stockText: "flash.rt.help_stock" },
	// the page's "original firmware" card (compact page) starts the restore task on this radio; its file is picked in rt_stock
	vendorRestore: () => null,
	compactBackup: true,
	release,
});
