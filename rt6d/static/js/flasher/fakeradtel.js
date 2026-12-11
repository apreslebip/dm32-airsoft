// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// A simulated Radtel radio (radtel.js) for the tests and the practice run, built from the radio's hardware spec only:
// switched on normally it answers the CPS read session (enter, 52 reads, leave) from a model of its external flash;
// switched on with PTT held it is the update mode, which acknowledges connect frames, the start frame and each data
// frame it checks (order, offset byte, checksum), and keeps the image written.
//
// It is stricter than the spec says the radio is, so a mistake in the page shows here: a start frame after other than three
// connect frames, a frame out of order or with a bad checksum, any byte that is not part of the two protocols (a CPS
// write command first of all) is refused and listed in `forbidden`.
//
// Faults: rawBlocks ("answer" | "silent" | "bad"): what a read of a block the CPS never reads gets; refuseFrame (n):
// answer FF to data frame n; silentAfter (n): no answer after data frame n; noise: 00 and 32 bytes between answers;
// bootMs: the update mode answers only that long after powerOn, then answers at once every connect frame that came
// while it started.

import { concat } from "./bytes.js?v=fac9657d00";
import { ACK, ERR, BLOCK, CPS_ENTER, CPS_LEAVE, CPS_READ, UP_CONNECT, UP_START, UP_DATA, UP_FRAME_LEN, UP_SUM_BIAS, UP_CONNECT_ACKS,
	readReply, blockList, layout } from "./radtel.js?v=fac9657d00";

const sum8 = (b, start = 0) => b.reduce((a, x) => (a + x) & 0xFF, start);
const starts = (buf, p) => buf.length >= p.length && p.every((x, i) => buf[i] === x);

// A block of the simulated external flash: a pattern of its index, with the calibration mark (0x9A) at the start of
// blocks 0 and 4 (external flash 0x000000 and its backup copy at 0x001000)
export function flashBlock(b) {
	const d = new Uint8Array(BLOCK);
	for (let i = 0; i < BLOCK; i++) d[i] = (b * 31 + i * 7) & 0xFF;
	if (b === 0 || b === 4) d[0] = 0x9A;
	return d;
}

export class FakeRadtel {
	constructor(board, { state = "normal", rawBlocks = "answer", refuseFrame = null, silentAfter = null, noise = false, bootMs = 0, delay = 0,
		app = null } = {}) {
		this.L = layout(board);
		this.cps = new Set(blockList(this.L.cpsBlocks));
		Object.assign(this, { rawBlocks, refuseFrame, silentAfter, noise, bootMs, delay });
		this.app = app || new Uint8Array(this.L.imageSize);	// the application area, as the update mode last wrote it
		this.reads = [];		// every block asked, in order
		this.forbidden = [];	// bytes that are no part of either protocol, as hex
		this.connects = 0;
		this.frames = 0;
		this.started = false;
		this.inbuf = new Uint8Array(0);
		const s = this.stream = {
			buf: new Uint8Array(0), waiters: [], lost: false, written: [],
			clear() { s.buf = new Uint8Array(0); },
			take(n) { const o = s.buf.slice(0, n); s.buf = s.buf.slice(n); return o; },
			write: async (b) => { s.written.push(b.slice()); this.feed(b); },
			arrived(ms) {
				return new Promise((ok) => {
					const done = () => { clearTimeout(timer); s.waiters = s.waiters.filter((w) => w !== done); ok(); };
					const timer = setTimeout(done, ms);
					s.waiters.push(done);
				});
			},
			async close() {},
		};
		this.powerOn(state === "update");
	}

	// Switched on: normally, or with PTT held (the update mode). Whatever was half sent is gone
	powerOn(ptt = false) {
		this.state = ptt ? "update" : "normal";
		this.cpsOpen = false;
		this.connects = 0;
		this.frames = 0;
		this.started = false;
		this.done = false;
		this.inbuf = new Uint8Array(0);
		this.upAt = Date.now() + (ptt ? this.bootMs : 0);
		this.early = 0;
	}

	powerOff() { this.state = "off"; this.inbuf = new Uint8Array(0); }

	send(b) {
		const go = () => {
			const out = this.noise ? concat(Uint8Array.of(0x00, 0x32), b) : b;
			this.stream.buf = concat(this.stream.buf, out);
			for (const w of this.stream.waiters) w();
		};
		if (this.delay) setTimeout(go, this.delay); else go();
	}

	refuse(what, n) {
		this.forbidden.push(`${what}: ${[...this.inbuf.subarray(0, Math.min(n, 8))].map((x) => x.toString(16).padStart(2, "0")).join(" ")}`);
		this.inbuf = this.inbuf.slice(n);
	}

	feed(b) {
		if (this.state === "off") return;
		this.inbuf = concat(this.inbuf, b);
		while (this.inbuf.length) {
			if (this.state === "normal" ? !this.normal() : !this.update()) return;
		}
	}

	// One CPS step; false: wait for more bytes
	normal() {
		const buf = this.inbuf;
		// a frame cut short: wait for the rest
		if (buf.length < 5 && (starts(CPS_ENTER, buf) || starts(CPS_LEAVE, buf))) return false;
		if (buf[0] === CPS_READ && buf.length < 4) return false;
		if (starts(buf, CPS_ENTER)) {
			this.inbuf = buf.slice(CPS_ENTER.length);
			this.cpsOpen = true;
			this.send(Uint8Array.of(ACK));
		} else if (starts(buf, CPS_LEAVE)) {
			this.inbuf = buf.slice(CPS_LEAVE.length);
			this.cpsOpen = false;
		} else if (buf[0] === CPS_READ && this.cpsOpen) {
			const block = (buf[1] << 8) | buf[2];
			if (sum8(buf.subarray(0, 3)) !== buf[3]) { this.refuse("read with a bad checksum", 4); return true; }
			this.inbuf = buf.slice(4);
			this.reads.push(block);
			if (this.cps.has(block) || this.rawBlocks === "answer") this.send(readReply(block, flashBlock(block)));
			else if (this.rawBlocks === "bad") { const r = readReply(block, flashBlock(block)); r[r.length - 1] ^= 0xFF; this.send(r); }
			// "silent": nothing
		} else {
			this.refuse(this.cpsOpen ? "not a CPS read (a write command?)" : "outside a CPS session", 1);
		}
		return true;
	}

	// One update mode step; false: wait for more bytes
	update() {
		const buf = this.inbuf;
		const up = Date.now() >= this.upAt;
		if (buf[0] === 0x39) {
			if (buf.length < 5) return false;
			if (starts(buf, UP_CONNECT)) {
				this.inbuf = buf.slice(5);
				if (!up) { this.early++; return true; }
				// lateAcks: the frames that came while it started are answered now
				const n = 1 + this.early;
				this.early = 0;
				this.connects += n;
				for (let i = 0; i < n; i++) this.send(Uint8Array.of(ACK));
			} else if (starts(buf, UP_START)) {
				this.inbuf = buf.slice(5);
				if (this.connects !== UP_CONNECT_ACKS || this.started) { this.forbidden.push(`start after ${this.connects} connect frames`); this.send(Uint8Array.of(ERR)); return true; }
				this.started = true;
				this.send(Uint8Array.of(ACK));
			} else {
				this.refuse("unknown update mode frame (the end frame?)", 5);
			}
			return true;
		}
		if (buf[0] === UP_DATA && this.started) {
			if (buf.length < UP_FRAME_LEN) return false;
			const f = buf.slice(0, UP_FRAME_LEN);
			this.inbuf = buf.slice(UP_FRAME_LEN);
			const i = this.frames;
			const ok = f[1] === ((i * 4) & 0xFF) && f[2] === 0 && sum8(f.subarray(0, UP_FRAME_LEN - 1), UP_SUM_BIAS) === f[UP_FRAME_LEN - 1] && i < this.L.frames;
			if (!ok) { this.forbidden.push(`data frame ${i}: out of order or bad checksum`); this.send(Uint8Array.of(ERR)); return true; }
			this.frames++;
			if (this.refuseFrame === this.frames) { this.send(Uint8Array.of(ERR)); return true; }
			this.app.set(f.subarray(3, 3 + BLOCK), i * BLOCK);
			if (this.frames === this.L.frames) this.done = true;
			if (this.silentAfter !== null && this.frames >= this.silentAfter) return true;
			this.send(Uint8Array.of(ACK));
			return true;
		}
		this.refuse(this.started ? "not a data frame" : "data before the start frame", 1);
		return true;
	}
}
