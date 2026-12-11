// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The Radtel serial protocols (backend "radtel-update", radtelui.js), from the radio's hardware spec only
// (docs/spec/hardware-rt6d.md section 2, docs/spec/hardware-rt6d-cps.md sections 1-3):
//
//   CPS read      the vendor programming software's read session, radio switched on normally, 115200 8N1, DTR on:
//                 enter "4R" frame and its ACK, 52 HH LL SS reads of 1 KB blocks (block index big-endian), leave frame.
//                 Read-only: this module has no write frame
//   update mode   the vendor update tool's write, radio switched on with PTT held: connect frames until the radio has
//                 acknowledged three, start, then one 1028-byte frame per ACK, 50 ms apart, the whole image area (246 KB)
//   images        an application linked at the radio's app_base, checked before anything is sent; the stock
//                 application from the vendor update tool, whose Intel HEX text sits in it as UTF-16LE
//
// The radio's layout (app_base, image size, the blocks to read) comes from its flash-boards.json entry (`radtel`), not
// from here. No DOM, so the Node tests use it (site/tests/radtel.test.mjs); fakeradtel.js plays the radio.

import { sleep } from "./bytes.js?v=fac9657d00";

export class RadtelError extends Error {
	constructor(message, code = "radtel") {
		super(message);
		this.code = code;
	}
}

export const BAUD = 115200;
export const ACK = 0x06, ERR = 0xFF;
export const BLOCK = 1024;

// CPS session (hardware-rt6d-cps.md 1.1)
export const CPS_ENTER = Uint8Array.of(0x34, 0x52, 0x05, 0x10, 0x9B);
export const CPS_LEAVE = Uint8Array.of(0x34, 0x52, 0x05, 0xEE, 0x79);
export const CPS_READ = 0x52;
export const CPS_REPLY_LEN = 3 + BLOCK + 1;

// Update mode (hardware-rt6d.md 2)
export const UP_CONNECT = Uint8Array.of(0x39, 0x33, 0x05, 0x10, 0xD3);
export const UP_START = Uint8Array.of(0x39, 0x33, 0x05, 0x55, 0x18);
export const UP_END = Uint8Array.of(0x39, 0x33, 0x05, 0xEE, 0xB1);	// in the spec; the vendor tool never sends it, nor does this module
export const UP_DATA = 0x57;
export const UP_FRAME_LEN = 3 + BLOCK + 1;
export const UP_SUM_BIAS = 0x52;
export const UP_CONNECT_ACKS = 3;	// connect 1; ACK 1 -> connect 2, ACK 2 -> connect 3, ACK 3 -> start (hardware-rt6d.md 2)
export const UP_IGNORED = [0x00, 0x32];	// bytes the vendor tool passes over while it waits
export const UP_PAUSE = 50;		// ms after each frame written, as the vendor tool waits
// Not in the spec, chosen here and not checked on a radio: connect sent again every UP_REPEAT ms until the first ACK
// (the spec says "repeated until ACK"), at most UP_WAIT ms of that, and UP_ACK_WAIT ms for each later answer
export const UP_REPEAT = 250, UP_WAIT = 30000, UP_ACK_WAIT = 3000;

const hexs = (b) => (b?.length ? [...b].map((x) => x.toString(16).padStart(2, "0")).join(" ") : "nothing");
const hex8 = (n) => "0x" + (n >>> 0).toString(16).toUpperCase().padStart(8, "0");
const sum8 = (b, start = 0) => b.reduce((a, x) => (a + x) & 0xFF, start);

// ---------------------------------------------------------------------------------------------------------------
// frames

// A CPS read request: 52, the block index big-endian, the 8-bit sum of those three
export function readRequest(block) {
	if (!(block >= 0 && block <= 0xFFFF)) throw new RangeError(`block ${block} is outside 0..65535`);
	const f = Uint8Array.of(CPS_READ, block >>> 8, block & 0xFF, 0);
	f[3] = sum8(f.subarray(0, 3));
	return f;
}

// The radio's answer to a read: 52, the block index, 1024 bytes, the 8-bit sum of the 1027 before it (the fake's, and the tests')
export function readReply(block, data) {
	if (data.length !== BLOCK) throw new RangeError(`a block holds ${BLOCK} bytes`);
	const r = new Uint8Array(CPS_REPLY_LEN);
	r.set([CPS_READ, block >>> 8, block & 0xFF]);
	r.set(data, 3);
	r[CPS_REPLY_LEN - 1] = sum8(r.subarray(0, CPS_REPLY_LEN - 1));
	return r;
}

// The 1024 bytes of a reply to readRequest(block), or RadtelError ("checksum", "echo")
export function parseReply(block, r) {
	if (r?.length !== CPS_REPLY_LEN || r[0] !== CPS_READ) throw new RadtelError(`the answer to the read of block ${block} is malformed: ${hexs(r?.subarray(0, 8))}`, "malformed");
	if (sum8(r.subarray(0, CPS_REPLY_LEN - 1)) !== r[CPS_REPLY_LEN - 1]) throw new RadtelError(`bad checksum in block ${block}`, "checksum");
	const got = (r[1] << 8) | r[2];
	if (got !== block) throw new RadtelError(`the radio answered block ${got} to the read of block ${block}`, "echo");
	return r.slice(3, 3 + BLOCK);
}

// One update data frame: 57, (offset / 256) mod 256, 00, 1024 bytes, (sum of the 1027 before it + 0x52) mod 256
export function dataFrame(offset, chunk) {
	if (offset % BLOCK) throw new RangeError("a frame starts on a 1 KB boundary");
	if (chunk.length !== BLOCK) throw new RangeError(`a frame carries ${BLOCK} bytes`);
	const f = new Uint8Array(UP_FRAME_LEN);
	f[0] = UP_DATA;
	f[1] = (offset >>> 8) & 0xFF;
	f[2] = 0;
	f.set(chunk, 3);
	f[UP_FRAME_LEN - 1] = sum8(f.subarray(0, UP_FRAME_LEN - 1), UP_SUM_BIAS);
	return f;
}

// ---------------------------------------------------------------------------------------------------------------
// the radio's layout: a flash-boards.json board's `radtel` entry, with the spec's values checked

// {appBase, imageSize, ramStart, ramEnd, frames, cpsBlocks, extraBlocks}: blocks as [first, last] ranges, inclusive
export function layout(board) {
	const r = board?.radtel;
	if (!r) throw new RadtelError(`${board?.name || "this radio"} has no Radtel layout`, "layout");
	const L = { appBase: board.app_base, imageSize: r.image_size, ramStart: r.ram[0], ramEnd: r.ram[1],
		cpsBlocks: r.cps_blocks, extraBlocks: r.extra_blocks || [] };
	if (L.imageSize % BLOCK) throw new RadtelError("the image size is not whole frames", "layout");
	L.frames = L.imageSize / BLOCK;
	return L;
}

export const blockList = (ranges) => ranges.flatMap(([a, b]) => Array.from({ length: b - a + 1 }, (_, i) => a + i));

// ---------------------------------------------------------------------------------------------------------------
// images

// Checks an application image for the radio before anything is sent: no larger than the image area, a vector table at
// its start for app_base (an initial stack pointer in the RAM, the reset, NMI and hard fault handlers Thumb addresses in
// the image). Returns {used, reset, sp}; throws RadtelError ("too_big", "empty", "vectors")
export function checkImage(L, image) {
	if (!image?.length) throw new RadtelError("the image is empty", "empty");
	if (image.length > L.imageSize)
		throw new RadtelError(`the image is ${image.length} bytes, more than the ${L.imageSize} bytes the radio takes from ${hex8(L.appBase)}`, "too_big");
	if (image.length < 64) throw new RadtelError("the image is too short to hold a vector table", "vectors");
	const word = (i) => (image[i * 4] | (image[i * 4 + 1] << 8) | (image[i * 4 + 2] << 16) | (image[i * 4 + 3] << 24)) >>> 0;
	// the data the image ends with, 00 bytes the padding would add anyway, don't count
	let used = image.length;
	while (used > 0 && image[used - 1] === 0) used--;
	const end = L.appBase + Math.max(used, 64);
	const sp = word(0);
	if (sp <= L.ramStart || sp > L.ramEnd || sp & 3)
		throw new RadtelError(`the image's initial stack pointer ${hex8(sp)} is not in the radio's RAM (${hex8(L.ramStart)}..${hex8(L.ramEnd)}): it is not an application for this radio`, "vectors");
	for (const [i, name] of [[1, "reset"], [2, "NMI"], [3, "hard fault"]]) {
		const v = word(i);
		if (!(v & 1) || (v & ~1) < L.appBase || (v & ~1) >= end)
			throw new RadtelError(`the image's ${name} handler ${hex8(v)} is not a Thumb address inside the image from ${hex8(L.appBase)}: it is not linked for this radio's application area`, "vectors");
	}
	return { used, reset: word(1), sp };
}

// The whole area the update writes: the image, then 00 (the vendor tool sends 00 where its image has no data)
export function padImage(L, image) {
	const out = new Uint8Array(L.imageSize);
	out.set(image);
	return out;
}

// Intel HEX text to {data: Map(addr -> byte runs), lo, hi}: data, extended linear address and end records; every
// record's checksum checked. The text stops at the end-of-file record
export function parseHex(text) {
	const runs = [];
	let base = 0, ended = false, lineNo = 0;
	for (const raw of text.split(/\r?\n|\r/)) {
		lineNo++;
		const line = raw.trim();
		if (!line) continue;
		if (ended) break;
		if (!/^:[0-9A-Fa-f]+$/.test(line) || line.length < 11 || (line.length - 1) % 2)
			throw new RadtelError(`line ${lineNo} of the HEX text is not a record: ${line.slice(0, 20)}`, "hex");
		const b = Uint8Array.from(line.slice(1).match(/../g), (x) => parseInt(x, 16));
		if (b[0] + 5 !== b.length) throw new RadtelError(`line ${lineNo} of the HEX text has the wrong length`, "hex");
		if (sum8(b)) throw new RadtelError(`line ${lineNo} of the HEX text has a bad checksum`, "hex");
		const type = b[3], at = (b[1] << 8) | b[2], data = b.subarray(4, 4 + b[0]);
		if (type === 0x00) runs.push([base + at, data]);
		else if (type === 0x01) ended = true;
		else if (type === 0x04) base = ((data[0] << 24) | (data[1] << 16)) >>> 0;
		else if (type === 0x02) base = ((data[0] << 8) | data[1]) << 4;
		else if (type !== 0x03 && type !== 0x05) throw new RadtelError(`line ${lineNo} of the HEX text has record type ${type}`, "hex");
	}
	if (!ended) throw new RadtelError("the HEX text has no end-of-file record: it is cut short", "hex");
	if (!runs.length) throw new RadtelError("the HEX text holds no data", "hex");
	return runs;
}

// HEX runs to the image from app_base: refused when data falls outside the image area (below it is the vendor's
// bootloader). Bytes no record gives stay 00, as the vendor tool sends them
export function hexImage(L, runs) {
	const out = new Uint8Array(L.imageSize);
	let top = 0;
	for (const [addr, data] of runs) {
		const off = addr - L.appBase;
		if (off < 0 || off + data.length > L.imageSize)
			throw new RadtelError(`the HEX data at ${hex8(addr)} is outside the application area ${hex8(L.appBase)}..${hex8(L.appBase + L.imageSize)}`, "hex_range");
		out.set(data, off);
		top = Math.max(top, off + data.length);
	}
	return { image: out, used: top };
}

// The marker the vendor update tool's HEX starts with: the extended linear address record for 0x0800xxxx
export const HEX_START = ":020000040800F2";

const utf16 = (s) => { const b = new Uint8Array(s.length * 2); for (let i = 0; i < s.length; i++) b[i * 2] = s.charCodeAt(i); return b; };
const HEX_CHAR = (c) => (c >= 0x30 && c <= 0x39) || (c >= 0x41 && c <= 0x46) || (c >= 0x61 && c <= 0x66) || c === 0x3A || c === 0x0D || c === 0x0A;

// The HEX text a picked file holds: a .hex file as it is (ASCII), or the vendor update tool, which carries it as UTF-16LE
// (the text from HEX_START to the first code unit that can't be HEX text). {text, from: "hex" | "tool"}, or RadtelError
export function findHex(bytes) {
	const start = new TextDecoder("latin1").decode(bytes.subarray(0, HEX_START.length));
	if (start.toUpperCase() === HEX_START) return { text: new TextDecoder("latin1").decode(bytes), from: "hex" };
	const mark = utf16(HEX_START);
	let at = -1;
	outer: for (let i = 0; i + mark.length <= bytes.length; i++) {
		if (bytes[i] !== mark[0]) continue;
		for (let k = 1; k < mark.length; k++) if (bytes[i + k] !== mark[k]) continue outer;
		at = i;
		break;
	}
	if (at < 0) throw new RadtelError("this file holds no firmware for this radio: no HEX text starting at 0x08000000 in UTF-16LE", "no_hex");
	let end = at;
	while (end + 1 < bytes.length && bytes[end + 1] === 0 && HEX_CHAR(bytes[end])) end += 2;
	let text = "";
	for (let i = at; i < end; i += 2) text += String.fromCharCode(bytes[i]);
	return { text, from: "tool" };
}

// The stock application from a file the user picked (the vendor update tool or a .hex): {image (the whole area, 00
// padded), used, from, check}; refused unless it fits the area and its vector table is this radio's
export function stockImage(L, bytes) {
	const { text, from } = findHex(bytes);
	const { image, used } = hexImage(L, parseHex(text));
	const check = checkImage(L, image.subarray(0, used));
	return { image, used, from, check };
}

// ---------------------------------------------------------------------------------------------------------------
// the radio, on a stream (SerialStream, or fakeradtel.js's): buf, take(n), clear(), write(bytes), arrived(ms), lost

class Session {
	constructor(stream, { log = () => {}, timeout = 1500 } = {}) {
		this.s = stream;
		this.log = log;
		this.timeout = timeout;
	}

	async waitFor(n, timeout = this.timeout) {
		const end = Date.now() + timeout;
		while (this.s.buf.length < n && Date.now() < end && !this.s.lost) {
			if (this.s.arrived) await this.s.arrived(Math.max(1, end - Date.now()));
			else await sleep(1);
		}
		return this.s.buf.length >= n;
	}

	// The next byte, or null after timeout
	async byte(timeout = this.timeout) {
		return (await this.waitFor(1, timeout)) ? this.s.take(1)[0] : null;
	}
}

// The CPS read session. A read is asked again (retries) on no answer or a bad reply; bytes before a reply's 52 are
// dropped, as the vendor CPS drops them
export class CpsReader extends Session {
	constructor(stream, opts = {}) {
		super(stream, opts);
		this.retries = opts.retries ?? 3;
		this.entered = false;
	}

	async enter() {
		this.s.clear();
		await this.s.write(CPS_ENTER);
		const b = await this.byte(this.timeout * 2);
		if (b !== ACK) throw new RadtelError(`no answer to the programming frame (${b === null ? "nothing" : hexs([b])}): is the radio on, with the cable in?`, "no_cps");
		this.entered = true;
	}

	// One block, once: its 1024 bytes, or RadtelError ("timeout", "checksum", "echo", "malformed")
	async readOnce(block, timeout = this.timeout) {
		this.s.clear();
		await this.s.write(readRequest(block));
		const end = Date.now() + timeout;
		// a reply starts with 52; anything before it is dropped
		for (;;) {
			if (!(await this.waitFor(1, Math.max(1, end - Date.now())))) throw new RadtelError(`no answer to the read of block ${block}`, "timeout");
			if (this.s.buf[0] === CPS_READ) break;
			this.s.take(1);
		}
		if (!(await this.waitFor(CPS_REPLY_LEN, Math.max(1, end - Date.now())))) {
			const got = this.s.buf.length;
			throw new RadtelError(`the answer to the read of block ${block} stopped after ${got} of ${CPS_REPLY_LEN} bytes`, "timeout");
		}
		return parseReply(block, this.s.take(CPS_REPLY_LEN));
	}

	// One block, asked again up to retries times; tries: what it took ({tries, error})
	async read(block, { retries = this.retries, timeout = this.timeout } = {}) {
		let err = null;
		for (let i = 0; i < retries; i++) {
			try {
				const d = await this.readOnce(block, timeout);
				if (i) this.log(`block ${block}: answered on try ${i + 1}`);
				return d;
			} catch (e) {
				if (!(e instanceof RadtelError)) throw e;
				err = e;
				// a late reply would be taken for the next one's: let the line go quiet first
				await sleep(Math.min(200, timeout / 4));
				this.s.clear();
			}
		}
		throw err;
	}

	async leave() {
		await this.s.write(CPS_LEAVE);
		this.entered = false;
	}
}

// The whole backup read: enter, every CPS block (required: one that fails ends the read with an error), then the extra
// blocks (calibration; tolerant: a block the radio doesn't answer is noted, two such in a row end the attempt), then
// leave, whatever happened. Returns {image (1 MiB-style sparse buffer up to the highest block read, unread blocks FF),
// read: Set of blocks, cps: [blocks], extra: {read: [], failed: [{block, error}], stopped}}
export async function readBackup(reader, L, { onBlock = () => {}, signal } = {}) {
	const cps = blockList(L.cpsBlocks), extra = blockList(L.extraBlocks).filter((b) => !cps.includes(b));
	const top = Math.max(...cps, ...extra) + 1;
	const image = new Uint8Array(top * BLOCK).fill(0xFF);
	const read = new Set();
	const total = cps.length + extra.length;
	const res = { image, read, cps, extra: { read: [], failed: [], stopped: null } };
	let done = 0;
	await reader.enter();
	try {
		for (const b of cps) {
			if (signal?.aborted) throw new RadtelError("stopped", "stopped");
			image.set(await reader.read(b), b * BLOCK);
			read.add(b);
			onBlock(++done, total, b);
		}
		let silent = 0;
		for (const b of extra) {
			if (signal?.aborted) throw new RadtelError("stopped", "stopped");
			try {
				image.set(await reader.read(b, { retries: 2 }), b * BLOCK);
				read.add(b);
				res.extra.read.push(b);
				silent = 0;
			} catch (e) {
				if (!(e instanceof RadtelError)) throw e;
				res.extra.failed.push({ block: b, error: e.message, code: e.code });
				reader.log(`block ${b}: ${e.message}`);
				if (e.code === "timeout" && ++silent >= 2) {
					res.extra.stopped = `no answer for blocks ${b - 1} and ${b}`;
					onBlock(total, total, b);
					break;
				}
			}
			onBlock(++done, total, b);
		}
	} finally {
		try { await reader.leave(); } catch (e) { /* the port is gone */ }
	}
	return res;
}

// The update mode write. stream: the port, radio switched on with PTT held (or about to be: connect is sent again every
// `repeat` ms until the first ACK, for up to `wait` ms)
export class UpdateWriter extends Session {
	constructor(stream, opts = {}) {
		super(stream, { timeout: UP_ACK_WAIT, ...opts });
		this.pause = opts.pause ?? UP_PAUSE;
		this.repeat = opts.repeat ?? UP_REPEAT;
		this.wait = opts.wait ?? UP_WAIT;
		this.connected = false;
	}

	// The next answer that counts: ACK or FF; 00 and 32 passed over. null: nothing in time
	async answer(timeout = this.timeout) {
		const end = Date.now() + timeout;
		for (;;) {
			const b = await this.byte(Math.max(1, end - Date.now()));
			if (b === null) return null;
			if (b === ACK || b === ERR) return b;
			if (!UP_IGNORED.includes(b)) this.log(`update mode: unexpected byte ${hexs([b])}, passed over`);
		}
	}

	// connect until the radio has acknowledged UP_CONNECT_ACKS times: each ACK but the last is answered with connect
	// again. The last ACK is the one start answers to (start sends the start frame)
	async connect({ signal } = {}) {
		this.s.clear();
		const end = Date.now() + this.wait;
		let acks = 0;
		await this.s.write(UP_CONNECT);
		while (acks === 0) {
			if (signal?.aborted) throw new RadtelError("stopped", "stopped");
			const b = await this.answer(this.repeat);
			if (b === ERR) throw new RadtelError("the radio answered the connect frame with an error (FF)", "refused");
			if (b === ACK) { acks = 1; break; }
			if (Date.now() > end) throw new RadtelError("no answer to the connect frame: is the radio in update mode (PTT held while switching on)?", "no_update_mode");
			await this.s.write(UP_CONNECT);
		}
		// connect frames sent while the radio was starting may each still be answered: those ACKs count, or one would
		// later be taken for the answer to the start frame
		await sleep(this.repeat);
		while (this.s.buf.length && acks < UP_CONNECT_ACKS) {
			const b = this.s.take(1)[0];
			if (b === ERR) throw new RadtelError("the radio answered a connect frame with an error (FF)", "refused");
			if (b === ACK) acks++;
		}
		if (this.s.take(this.s.buf.length).includes(ACK)) throw new RadtelError(`the radio acknowledged more connect frames than ${UP_CONNECT_ACKS}: switch it off and on with PTT held, then try again`, "extra_acks");
		while (acks < UP_CONNECT_ACKS) {
			await this.s.write(UP_CONNECT);
			const b = await this.answer();
			if (b === ERR) throw new RadtelError(`the radio answered connect frame ${acks + 1} with an error (FF)`, "refused");
			if (b === null) throw new RadtelError(`no answer to connect frame ${acks + 1}`, "no_update_mode");
			acks++;
		}
		this.connected = true;
	}

	// The start frame, then every frame of the padded image, each sent on the ACK to the frame before it. No end frame
	// and no wait for an ACK after the last frame, as the vendor tool. onFrame(i, n); signal stops between frames.
	// Returns {frames, last}: last is the byte the radio sent within lastWait ms of the last frame, or null
	async write(L, image, { onFrame = () => {}, signal, lastWait = 1000 } = {}) {
		if (!this.connected) throw new RadtelError("not connected to the update mode", "state");
		const data = padImage(L, image);
		await this.s.write(UP_START);
		for (let i = 0; i < L.frames; i++) {
			const b = await this.answer();
			if (b === ERR) throw new RadtelError(i ? `the radio refused frame ${i} (FF): switch it off and on with PTT held, then write again` : "the radio refused the start frame (FF)", "refused");
			if (b === null) throw new RadtelError(i ? `no answer after frame ${i} of ${L.frames}: switch the radio off and on with PTT held, then write again` : "no answer to the start frame", "timeout");
			if (signal?.aborted) throw new RadtelError(`stopped after ${i} of ${L.frames} frames: switch the radio off and on with PTT held, then write again`, "stopped");
			await this.s.write(dataFrame(i * BLOCK, data.subarray(i * BLOCK, (i + 1) * BLOCK)));
			onFrame(i + 1, L.frames);
			if (this.pause) await sleep(this.pause);
		}
		// listen only: whatever the radio says after the last frame goes in the log
		const last = await this.byte(lastWait);
		if (last === ERR) throw new RadtelError("the radio answered the last frame with an error (FF)", "refused");
		this.connected = false;
		return { frames: L.frames, last };
	}
}
