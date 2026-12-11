// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The Radtel protocols (radtel.js) against the bytes the radio's spec gives (docs/spec/hardware-rt6d.md 2,
// hardware-rt6d-cps.md 1-3) and against the simulated radio (fakeradtel.js): the CPS backup read, tolerant of the blocks
// past the CPS's, the update mode write in the vendor tool's order, the image checks and the stock application taken out of
// the vendor update tool. Run with site/tests/run.sh.

import { test } from "node:test";
import assert from "node:assert/strict";
import { readFileSync } from "node:fs";
import { fileURLToPath } from "node:url";

const R = await import("../static/js/flasher/radtel.js");
const { FakeRadtel, flashBlock } = await import("../static/js/flasher/fakeradtel.js");
const { equal } = await import("../static/js/flasher/bytes.js");

const DECL = JSON.parse(readFileSync(fileURLToPath(new URL("../../tools/apreslebip_rt6d.json", import.meta.url)), "utf8"));
const BOARD = DECL.board;
const L = R.layout(BOARD);
const bytes = (...x) => Uint8Array.from(x);

// An application image for the radio: a vector table for app_base and the RAM top, then a pattern
function app(n = 40 * 1024, { sp = L.ramEnd, base = L.appBase } = {}) {
	const img = new Uint8Array(n);
	for (let i = 64; i < n; i++) img[i] = (i * 7 + 3) & 0xFF;
	const dv = new DataView(img.buffer);
	dv.setUint32(0, sp, true);
	for (let i = 1; i < 16; i++) dv.setUint32(i * 4, (base + 0x400 + i * 8) | 1, true);
	return img;
}

// Intel HEX text of an image at addr: extended linear address records, 16-byte data records, the end record
function toHex(img, addr, { eof = true, from = 0 } = {}) {
	const rec = (type, at, data) => {
		const b = [data.length, (at >> 8) & 0xFF, at & 0xFF, type, ...data];
		b.push((0x100 - (b.reduce((a, x) => a + x, 0) & 0xFF)) & 0xFF);
		return ":" + b.map((x) => x.toString(16).toUpperCase().padStart(2, "0")).join("");
	};
	const lines = [];
	let hi = -1;
	for (let o = from; o < img.length; o += 16) {
		const a = addr + o;
		if (a >>> 16 !== hi) { hi = a >>> 16; lines.push(rec(4, 0, [hi >> 8, hi & 0xFF])); }
		lines.push(rec(0, a & 0xFFFF, [...img.subarray(o, Math.min(o + 16, img.length))]));
	}
	if (eof) lines.push(":00000001FF");
	return lines.join("\r\n") + "\r\n";
}
const utf16 = (s) => { const b = new Uint8Array(s.length * 2); for (let i = 0; i < s.length; i++) b[i * 2] = s.charCodeAt(i); return b; };
// A stand-in for the vendor update tool: some bytes, another UTF-16 string, the HEX as UTF-16LE, then a heap byte
function vendorTool(text) {
	const head = new Uint8Array(4096); head.set([0x4D, 0x5A]);
	return Uint8Array.from([...head, ...utf16("Radtel update"), 0x01, 0x91, ...utf16(text), 0x01, 0x00, ...new Uint8Array(512)]);
}

test("frames: the spec's bytes", () => {
	assert.deepEqual(R.readRequest(8), bytes(0x52, 0x00, 0x08, 0x5A));
	assert.deepEqual(R.readRequest(0), bytes(0x52, 0x00, 0x00, 0x52));
	assert.equal(R.readRequest(1019)[1], 0x03, "the block index is big-endian");
	for (const f of [R.CPS_ENTER, R.CPS_LEAVE]) assert.equal(f.subarray(0, 4).reduce((a, x) => (a + x) & 0xFF, 0), f[4]);
	const f0 = R.dataFrame(0, new Uint8Array(1024));
	assert.equal(f0.length, 1028);
	assert.deepEqual([...f0.subarray(0, 3)], [0x57, 0x00, 0x00]);
	assert.equal(f0[1027], (0x57 + 0x52) & 0xFF, "checksum: the sum of the 1027 bytes before it, plus 0x52");
	assert.equal(R.dataFrame(1024, new Uint8Array(1024))[1], 4, "offset / 256");
	assert.equal(R.dataFrame(0x10000, new Uint8Array(1024))[1], 0, "repeats every 64 KB");
	assert.equal(R.dataFrame(0x3D400, new Uint8Array(1024))[1], 0xD4);
	const chunk = new Uint8Array(1024).fill(0xFF);
	assert.equal(R.dataFrame(0, chunk)[1027], (0x57 + 1024 * 0xFF + 0x52) & 0xFF);
});

test("CPS reply: checksum and echo checked", () => {
	const d = flashBlock(12);
	assert.ok(equal(R.parseReply(12, R.readReply(12, d)), d));
	const bad = R.readReply(12, d); bad[100] ^= 1;
	assert.throws(() => R.parseReply(12, bad), (e) => e.code === "checksum");
	assert.throws(() => R.parseReply(13, R.readReply(12, d)), (e) => e.code === "echo");
	assert.throws(() => R.parseReply(12, R.readReply(12, d).subarray(0, 900)), (e) => e.code === "malformed");
});

test("layout: the RT-6D's numbers from the spec", () => {
	assert.equal(L.appBase, 0x08002800);
	assert.equal(L.imageSize, 0x3D800);
	assert.equal(L.frames, 246);
	assert.equal(L.appBase + L.imageSize, 0x08040000);
	const cps = R.blockList(L.cpsBlocks);
	// the CPS's read sequence (527 replies) plus the GPS track log it reads in its own session
	assert.equal(cps.length, 527 + 48);
	assert.deepEqual(cps.slice(0, 3), [8, 16, 17]);
	assert.equal(cps.at(-1), 1019);
});

test("image checks: size, stack pointer and handlers for app_base", () => {
	assert.equal(R.checkImage(L, app()).sp, L.ramEnd);
	assert.equal(R.checkImage(L, app(L.imageSize)).used, L.imageSize);
	assert.throws(() => R.checkImage(L, app(L.imageSize + 1)), (e) => e.code === "too_big");
	assert.throws(() => R.checkImage(L, new Uint8Array(0)), (e) => e.code === "empty");
	assert.throws(() => R.checkImage(L, app(4096, { sp: 0x20020000 })), (e) => e.code === "vectors");
	assert.throws(() => R.checkImage(L, app(4096, { base: 0x08000000 })), (e) => e.code === "vectors", "linked at the start of flash");
	const even = app(); new DataView(even.buffer).setUint32(4, L.appBase + 0x400, true);
	assert.throws(() => R.checkImage(L, even), (e) => e.code === "vectors", "not a Thumb address");
	const past = app(2048); new DataView(past.buffer).setUint32(4, (L.appBase + 0x10000) | 1, true);
	assert.throws(() => R.checkImage(L, past), (e) => e.code === "vectors", "reset handler past the image");
	const padded = R.padImage(L, app(1000));
	assert.equal(padded.length, L.imageSize);
	assert.ok(padded.subarray(1000).every((b) => b === 0), "padded with 00, as the vendor tool");
});

test("stock application: taken out of the update tool's UTF-16LE HEX, or a .hex file, padded with 00", () => {
	const img = app(30 * 1024);
	const hexText = ":020000040800F2\r\n" + toHex(img, L.appBase).replace(/^:020000040800F2\r\n/, "");
	const st = R.stockImage(L, vendorTool(hexText));
	assert.equal(st.from, "tool");
	assert.equal(st.used, img.length);
	assert.ok(equal(st.image.subarray(0, img.length), img));
	assert.ok(st.image.subarray(img.length).every((b) => b === 0));
	assert.equal(st.image.length, L.imageSize);
	const plain = R.stockImage(L, new TextEncoder().encode(hexText));
	assert.equal(plain.from, "hex");
	assert.ok(equal(plain.image, st.image));
	// refused: no HEX, a record below the application, no end record, a bad checksum, someone else's image
	assert.throws(() => R.stockImage(L, new Uint8Array(5000)), (e) => e.code === "no_hex");
	assert.throws(() => R.stockImage(L, vendorTool(toHex(img, 0x08000000))), (e) => e.code === "hex_range");
	assert.throws(() => R.stockImage(L, vendorTool(toHex(img, L.appBase, { eof: false }))), (e) => e.code === "hex");
	const broken = hexText.replace(/:10(....)00(..)/, (m, a, b) => `:10${a}00${b === "00" ? "11" : "00"}`);
	assert.throws(() => R.stockImage(L, vendorTool(broken)), (e) => e.code === "hex");
	assert.throws(() => R.stockImage(L, vendorTool(toHex(app(4096, { base: 0x08000000 }), L.appBase))), (e) => e.code === "vectors");
});

test("backup: enter, every CPS block, blocks 0-15, leave; nothing else sent", async () => {
	const fake = new FakeRadtel(BOARD);
	const reader = new R.CpsReader(fake.stream, { timeout: 200 });
	let last = 0;
	const res = await R.readBackup(reader, L, { onBlock: (i) => { last = i; } });
	const cps = R.blockList(L.cpsBlocks), extra = R.blockList(L.extraBlocks).filter((b) => b !== 8);
	assert.deepEqual(fake.reads, [...cps, ...extra], "the CPS's order, then the calibration blocks");
	assert.equal(last, cps.length + extra.length);
	for (const b of [0, 4, 8, 16, 1015, 1019]) assert.ok(equal(res.image.subarray(b * 1024, (b + 1) * 1024), flashBlock(b)));
	assert.equal(res.image[0], 0x9A, "the calibration mark");
	assert.ok(equal(res.image.subarray(15 * 1024, 16 * 1024), flashBlock(15)), "the last calibration-area block");
	assert.ok(res.image.subarray(64 * 1024, 112 * 1024).every((b) => b === 0xFF), "blocks never read stay FF");
	assert.deepEqual(fake.forbidden, []);
	const w = fake.stream.written;
	assert.deepEqual(w[0], R.CPS_ENTER);
	assert.deepEqual(w.at(-1), R.CPS_LEAVE);
	assert.ok(w.slice(1, -1).every((f) => f.length === 4 && f[0] === R.CPS_READ), "only read requests between enter and leave");
	assert.equal(fake.cpsOpen, false);
});

test("backup: a radio that ignores the blocks the CPS never reads keeps the rest, says so, and still leaves", async () => {
	const fake = new FakeRadtel(BOARD, { rawBlocks: "silent" });
	const res = await R.readBackup(new R.CpsReader(fake.stream, { timeout: 60 }), L);
	assert.equal(res.extra.read.length, 0);
	assert.equal(res.extra.failed.length, 2, "two blocks without an answer end the attempt");
	assert.match(res.extra.stopped, /no answer/);
	assert.ok(res.cps.every((b) => res.read.has(b)), "every CPS block kept");
	assert.deepEqual(fake.stream.written.at(-1), R.CPS_LEAVE);
	// answers with a bad checksum: each block noted, the attempt goes on
	const bad = new FakeRadtel(BOARD, { rawBlocks: "bad" });
	const r2 = await R.readBackup(new R.CpsReader(bad.stream, { timeout: 60 }), L);
	assert.equal(r2.extra.failed.length, 15);
	assert.ok(r2.extra.failed.every((f) => f.code === "checksum"));
	assert.equal(r2.extra.stopped, null);
});

test("backup: a CPS block that never comes ends the read with an error, after the leave frame", async () => {
	const fake = new FakeRadtel(BOARD);
	fake.cps.delete(500);
	fake.rawBlocks = "silent";
	await assert.rejects(R.readBackup(new R.CpsReader(fake.stream, { timeout: 60 }), L), (e) => e.code === "timeout" && /500/.test(e.message));
	assert.deepEqual(fake.stream.written.at(-1), R.CPS_LEAVE);
	assert.equal(fake.reads.filter((b) => b === 500).length, 3, "asked three times");
	// a radio that is off or in update mode: no answer to the enter frame
	const off = new FakeRadtel(BOARD, { state: "update" });
	await assert.rejects(new R.CpsReader(off.stream, { timeout: 60 }).enter(), (e) => e.code === "no_cps");
});

async function install(fake, img, opts = {}) {
	const w = new R.UpdateWriter(fake.stream, { pause: 0, repeat: 50, wait: 2000, timeout: 300, ...opts });
	await w.connect();
	return w.write(L, img);
}

test("update mode: exactly three connect frames, then start, then 246 frames each on an ACK, no end frame", async () => {
	const fake = new FakeRadtel(BOARD, { state: "update" });
	const img = app();
	const r = await install(fake, img);
	assert.equal(r.frames, 246);
	assert.equal(fake.connects, 3);
	assert.equal(fake.frames, 246);
	assert.ok(equal(fake.app, R.padImage(L, img)));
	assert.deepEqual(fake.forbidden, []);
	const w = fake.stream.written;
	assert.equal(w.filter((f) => equal(f, R.UP_CONNECT)).length, 3);
	// the order of hardware-rt6d.md 2: connect 1, (ACK) connect 2, (ACK) connect 3, (ACK) start, (ACK) data...
	assert.deepEqual(w.slice(0, 4).map((f) => (equal(f, R.UP_CONNECT) ? "connect" : equal(f, R.UP_START) ? "start" : "other")),
		["connect", "connect", "connect", "start"]);
	assert.equal(w[4][0], R.UP_DATA);
	assert.equal(w.filter((f) => equal(f, R.UP_START)).length, 1);
	assert.ok(!w.some((f) => equal(f, R.UP_END)), "the vendor tool never sends the end frame");
	assert.equal(w.filter((f) => f[0] === R.UP_DATA).length, 246);
	// the answers the vendor tool passes over (00, 32) don't count
	const noisy = new FakeRadtel(BOARD, { state: "update", noise: true });
	await install(noisy, img);
	assert.ok(equal(noisy.app, R.padImage(L, img)));
	assert.deepEqual(noisy.forbidden, []);
});

test("update mode: connect frames sent while the radio starts; answered late, they count", async () => {
	// connect at 0 and 50 ms while it starts (answered late), at 100 ms once it is up: three ACKs at once, then start
	const fake = new FakeRadtel(BOARD, { state: "update", bootMs: 75 });
	await install(fake, app(), { repeat: 50 });
	assert.equal(fake.connects, 3);
	assert.deepEqual(fake.forbidden, []);
	assert.equal(fake.frames, 246);
	// more ACKs than the three: nothing is written, the user starts again
	const many = new FakeRadtel(BOARD, { state: "update", bootMs: 330 });
	await assert.rejects(install(many, app(), { repeat: 50 }), (e) => e.code === "extra_acks");
	assert.equal(many.frames, 0);
	assert.equal(many.started, false);
});

test("the simulated radio refuses a start frame after two or four connect frames", async () => {
	for (const n of [2, 4]) {
		const fake = new FakeRadtel(BOARD, { state: "update" });
		for (let i = 0; i < n; i++) await fake.stream.write(R.UP_CONNECT);
		fake.stream.clear();
		await fake.stream.write(R.UP_START);
		assert.deepEqual([...fake.stream.buf], [R.ERR]);
		assert.equal(fake.started, false);
		assert.match(fake.forbidden[0], new RegExp(`start after ${n} connect`));
	}
});

test("update mode: a refused frame, a radio that goes quiet, a radio not in update mode", async () => {
	const fake = new FakeRadtel(BOARD, { state: "update", refuseFrame: 10 });
	await assert.rejects(install(fake, app()), (e) => e.code === "refused" && /frame 10/.test(e.message));
	const quiet = new FakeRadtel(BOARD, { state: "update", silentAfter: 5 });
	await assert.rejects(install(quiet, app(), { timeout: 100 }), (e) => e.code === "timeout" && /after frame 5/.test(e.message));
	const normal = new FakeRadtel(BOARD);
	await assert.rejects(install(normal, app(), { wait: 200 }), (e) => e.code === "no_update_mode");
	assert.equal(normal.frames, 0);
	// stopped between frames
	const stopped = new FakeRadtel(BOARD, { state: "update" });
	const ctl = new AbortController();
	const w = new R.UpdateWriter(stopped.stream, { pause: 0, repeat: 50 });
	await w.connect();
	await assert.rejects(w.write(L, app(), { signal: ctl.signal, onFrame: (i) => { if (i === 3) ctl.abort(); } }), (e) => e.code === "stopped");
	assert.equal(stopped.frames, 3);
});

test("the stock application goes back the same way", async () => {
	const img = app(60 * 1024);
	const st = R.stockImage(L, vendorTool(toHex(img, L.appBase)));
	const fake = new FakeRadtel(BOARD, { state: "update" });
	await install(fake, st.image.subarray(0, st.used));
	assert.ok(equal(fake.app, st.image));
});
