<!-- SPDX-License-Identifier: MIT -->
# RT-6D PRO stock firmware V2.09: MCU <-> HF6853 (DMR chip) link

Source: `upd/fw209.bin` (application at 0x08002800). All addresses are MCU code addresses in that image.
Legend: **(C)** confirmed from code (how is stated), **(I)** inferred, **(?)** open question.
Clean-room: facts only (byte layouts, pins, values, sequences, timings).

---

## 0. Correction: which UART talks to the HF6853

| UART | Pins | Baud | Role |
|---|---|---|---|
| **USART3** | PB10 (TX) / PB11 (RX), AF7 | 115200, 8N1 (init 0x08019602, data-bits/stop args = 0) | **HF6853 link** (C: every DMR frame builder sends through the USART3 byte sender 0x08008DF4; the 0x68-frame parser 0x08023980 reads the USART3 RX ring) |
| USART6 | PA11 / PA12, AF8 | 115200 (0x0801960E); 256000 only in a special boot-key mode (0x0800371E) | **PC programming / debug port**, not the DMR chip (C: its parser 0x0802BD74 handles the CPS protocol and shows "PC Programming" at 0x08024498) |

The task brief assumed USART6 = DMR link; the code says otherwise. USART6 RX ISR 0x0802D4A8 fills a 4096-byte ring (0x200081A0, write index 0x20001254); USART3 RX ISR 0x0802D00C fills a 1024-byte ring (0x20007426, write index 0x20001200, read index 0x20001204) (C).

Byte-level bridging between the two (used for DMR-chip update and PC debug) is described in section 7.

---

## 1. Frame format (MCU <-> HF6853, USART3)

Same layout in both directions (C: TX builders 0x080261E0 / 0x08026260, RX parser 0x08023980).

| Offset | Size | Field | Notes |
|---|---|---|---|
| 0 | 1 | Sync | always **0x68** (C) |
| 1 | 1 | Command | opcode, 0x00..0xC0 handled by RX dispatcher (C: bound check 0xC1 at 0x0800837A) |
| 2 | 1 | Type | MCU->chip: always **0x01** (request). Chip->MCU: **0x00** = response to a request, **0x02** = unsolicited notification (C: handlers for cmd 0x07, 0x09, 0x0A test these values). Cmd 0x3E response handler tests this byte for 0x3E / 0x3F (?) |
| 3 | 1 | Status / argument | MCU->chip: argument (usually 0x01; for cmd 0x06 = 0x01 start / 0xFF stop). Chip->MCU: result or event code (0x00 = OK) (C) |
| 4 | 2 | Checksum | big-endian (C) |
| 6 | 2 | Payload length N | big-endian; RX rejects N >= 512 (C 0x080239DC) |
| 8 | N | Payload | |
| 8+N | 1 | Terminator | always **0x10** (C 0x08023A16 / 0x080262A2) |

Total frame length = N + 9 (C).

### Checksum (C: 0x080033D4, used by both builders and the parser)
- Standard 16-bit one's-complement "Internet checksum" (RFC 1071): the whole frame (all N+9 bytes) is summed as big-endian 16-bit words with bytes 4-5 set to 0xFF 0xFF during the computation; a trailing odd byte counts as the high byte of a word; carries are folded; the result is inverted. Because 0xFFFF is "negative zero" in one's-complement, this equals the RFC 1071 checksum with the field treated as zero.
- Stored big-endian in bytes 4-5.
- Test vectors (computed with the algorithm above):
  - version query: `68 25 01 01 95 C8 00 01 01 10`
  - empty RX group list: `68 84 01 01 96 69 00 01 00 10`
  - mic gain 10: `68 0B 01 01 8C E2 00 01 0A 10`
- **(?)** Four constant frames in flash are sent with checksum `00 00` (cmd 0x3E at 0x080097F8, 0x42 at 0x080097A4, 0x84 at 0x080096CC, 0x5D at 0x08008F88). Either the HF6853 does not verify the checksum or it accepts 0x0000. A new firmware should send the correct value.

### RX delimiting (C: 0x08023980, called from the poll routine 0x08003666)
1. Needs at least 9 unread bytes in the ring.
2. If the byte at the read position is not 0x68, drop one byte and return.
3. Read N from offsets 6-7; if N >= 512, drop one byte.
4. Wait until N+9 bytes are available.
5. If byte at offset N+8 is not 0x10, drop one byte.
6. Copy the frame to 0x20007840, set bytes 4-5 to 0xFFFF, recompute the checksum and compare with the received big-endian value; mismatch -> drop one byte (byte-wise resync).
7. Match -> consume N+9 bytes and dispatch (0x0800836C).

### Request/response mechanism (C)
- The dispatcher stores byte 3 of **every** received frame into a 256-byte table at 0x20007327 indexed by the command byte (0x08008374). The table is initialised to 0xFF (0x0801998C).
- Senders set table[cmd] = 0xFF, send the frame byte by byte (blocking, 0x08008DD8), load a timeout counter (0x20001226, decremented in the TMR1 ISR 0x0802915C at 0x08029292), then spin on the poll routine until table[cmd] != 0xFF or the counter reaches 0. No retry; the result is usually ignored except where noted.
- So a "reply" = any frame from the chip with the same command byte; its byte 3 = result (0x00 = success, e.g. SMS: 0 -> "Send OK", else "Send Failed", 0x08021656).
- Tick: TMR1 period register 975, prescaler 47 -> 46848 timer clocks. With a 48 MHz timer clock this is ~0.98 ms (I: TMR2 is set to 500 x 12 = 6000 clocks, which gives 8 kHz at 48 MHz, a typical audio rate). Treat timeout values below as ~milliseconds (I).

---

## 2. Power-up and handshake

### GPIO roles around the HF6853

| Pin | DMR mode | Analog mode | Role | Evidence |
|---|---|---|---|---|
| **PF8** | high | (stays high) | **HF6853 power enable** (DIG POWER-EN) (I, strong) | set high at 0x0800A19C before waiting for the chip's ready frame; if no ready frame in 3000 ticks, driven low 1000 ms and retried (0x0800A1C8); low in the power-off routine (0x08028F1C) and in the GPIO default init (0x08016992); low->200 ms->high in the chip-update boot mode (0x080036AE / 0x08003700) |
| **PB2** | high | low | mode-level switch, most likely **DIG/ANA-SW** (I) | set at 0x08028E78 (enter DMR), cleared at 0x08028EB4 (enter analog) |
| **PC6** | low on entry; high during a received DMR call; low at call end | high | audio-path switch, most likely **DIG/ANA AF-SW** or AF mute (I) | cleared at 0x08028E48 (enter DMR) and at DMR RX end 0x080154EC; set at DMR call-in display 0x0800DF04 and at enter-analog 0x08028EBC |
| **PA13** | high while the chip reports voice audio (cmd 0x59 p0=1), low at end | used by analog too | **speaker amplifier enable** (I) | 0x08008C86 (set, gated by a setting byte at settings+0x354), 0x08008CDA / 0x080154A0 (clear) |
| **PF6** | low if channel RX freq >= 240 MHz, high otherwise, set just before PTT | - | band (VHF/UHF) path select for TX (I) | 0x0800A0F8..0x0800A106; flag 0x20001208 set by the channel-config builder when RX freq >= 24,000,000 x 10 Hz |
| PC7 / PC8 / PC9 | **inputs** (released) | push-pull outputs | BK4819 3-wire bus (see section 5) | 0x08028E5E..0x08028E70 / 0x08028E8E..0x08028EA0 |

### Boot sequence (C: 0x0800A184, called from the boot routine at 0x08003798, after USART3 init)
1. Fill frame buffer and the status table with 0xFF.
2. Enter DMR GPIO mode (section 5): PC6 low, BK4819 soft reset, 10 ms, release PC7/8/9, PB2 high.
3. PF8 high. Load timeout 3000.
4. Poll until a frame with **command 0x1A and byte3 = 0x00** has arrived (= HF6853 "ready"; I). If the timeout expires: PF8 low, wait 1000 ms, go back to step 3 (endless retry).
5. Send in this order (each waits for its reply, timeout 100):
   | Cmd | Payload | Meaning |
   |---|---|---|
   | 0x25 | `01` | firmware version query (C: reply parsed into "aa.bb.cc.dd" shown after "DMR :" in the About screen) |
   | 0x57 | `00 00` | (?) |
   | 0x45 | `02` | (?) |
   | 0x48 | `0F` | (?) |
   | 0x49 | `01 00` | noise reduction TX=1, RX=0 (I; same opcode as section 3) |
   | 0x4C | `01` | (?) also sent when the PC "digital debug" mode starts (0x0802B626) |
6. Mode flag 0x2000110A = 0 (digital), "full settings pending" flag 0x2000111E = 1 (next channel load sends the global settings block).

Version reply (cmd 0x25, C 0x08008A68): only parsed if byte3 = 0; payload bytes 0..3 are printed nibble by nibble as two hex digits each, separated by dots.

---

## 3. Command set

Direction: M->C = MCU to HF6853, C->M = HF6853 to MCU. "B1" = sent through the 1-byte-payload builder 0x080261E0, "B2" = through the variable builder 0x08026260. Timeout in ticks.

### 3.1 Configuration (M->C), sent on every DMR channel load (C: 0x0802602C)
Order on a DMR channel (channel byte 0 bits 7-6 = 0):
1. (wait while a busy flag 0x20001230 is set, up to its counter + 10 ms)
2. If currently in analog mode: switch GPIO to DMR (section 5).
3. **0x3E** constant frame (below), then 20 ms delay.
4. **0x82** channel configuration.
5. **0x62** promiscuous.
6. Only once after boot (flag 0x2000111E): 0x02, 0x0B, 0x4D, 0x55, 0x5D, 0x0C, 0x49 (global settings).
7. **0x2A** own ID.
8. **0x84** RX group list.
9. **0x81** encryption key.

| Cmd | Payload (offsets in payload) | Source / meaning | Status |
|---|---|---|---|
| 0x3E | 15 bytes, all `0F` (constant frame, checksum 0000) | sent before every reconfiguration and before switching to analog; reply handled at 0x08008BF6 | meaning (?) — "stop / idle" (I, weak) |
| **0x82** | 20 bytes: [0] time slot, 1 or 2 (= channel byte0 bit1 + 1); [1] colour code (channel byte1 bits 7-4); [2] dual-slot flag (channel byte0 bit2); [3..6] RX frequency in Hz, big-endian (channel bytes 5..8 are a little-endian u32 in 10 Hz units, multiplied by 10); [7..10] TX frequency in Hz, BE (channel bytes 9..12 x 10); [11] call type of the channel's TX contact: 1 private, 2 group, 4 all-call; [12..15] that contact's ID, BE, or `AA AA AA AA` for all-call; [16] 0; [17] TX power: 1 high / 0 low (channel byte2 bits 7-6 == 1); [18] 0; [19] encryption key index low byte (channel byte 20) | builder 0x08009354, timeout 100 | layout (C); slot, dual slot, promiscuous bits (C: UI toggles at 0x08011498, 0x080116BC, 0x08011616 show "Promiscuous", "DMR Time Slot", "Dual Slot"); colour code nibble and power (I/C: power bits confirmed by the "Power: High" toggle at 0x080106F6) |
| **0x62** | 2 bytes: `[p, p]` with p = channel byte0 bit0 (promiscuous on/off) | 0x0800932A | (C) |
| **0x2A** | 4 bytes: own radio ID, **little-endian** u32 | channel bytes 22..25 if channel byte0 bit3 ("Channel ID") is set, else the global "Personal ID" (settings+0x180) — 0x08009642 | (C) |
| **0x84** | [0] count n, then n x 4-byte group IDs, big-endian | builder 0x0800954C: list record at external flash 0xC6000 + idx x 80, 32 u16 contact indices at +16, only contacts of type group are included; idx = channel byte19 - 1. If channel byte19 = 0: constant frame with payload `00` (timeout 10) | (C) — RX talkgroup list |
| **0x81** | key index 0: `00 00`. Otherwise [0] key index, [1] algorithm code, [2..] key: record type 0 -> code 1 + 5-byte key; type 1 -> code 4 + 16-byte key; type 2 -> code 5 + 32-byte key | builder 0x080094B4; key record at external flash 0xD0000 + (idx-1) x 48, type at +1, key bytes at +16; idx = channel bytes 20-21 (u16) | layout (C); algorithm names (I: 40-bit basic/ARC4, AES-128, AES-256) |
| 0x02 | 1 byte, 0..24 | settings+0x188 "SPK Gain" (menu 0x0801E8B6) | (C) |
| 0x0B | 1 byte, 0..24 | settings+0x187 "MIC Gain" | (C) |
| 0x4D | 1 byte, 0..16 | settings+0x193 "SQ Level" | (C) |
| 0x55 | 1 byte: 1 Hytera, 2 Motorola | (settings+0x196 bit0) + 1, menu item "SMS Format" | (C) |
| 0x5D | 22 bytes: [0] on/off (settings+0x195 bit0), then constant `0A FF C8 01 28 FF 14 02 50 FF 14 03 50 FF 14 04 50 FF 14 05 50`; constant frame, checksum 0000, timeout 10 | menu item adjacent to "Send DTMF" (?) | bytes (C), meaning (?) |
| 0x0C | 1 byte: 0 if a mode flag (0x20003A1C+2) = 1, else settings+0x63 "Save Mode" (0..3) | also sent by the FM-radio screen | (I) power-save level |
| 0x49 | 4 bytes `[tx, rx, 00, 00]`: settings+0x185 "TX Denoise", +0x186 "RX Denoise" (0..4) | 0x08008D88 | (C) |

### 3.2 Calls / PTT (M->C)

| Cmd | Payload | When | Status |
|---|---|---|---|
| **0x06**, byte3 = **0x01** | 5 bytes: [0] call type 1 private / 2 group / 4 all-call; [1..4] destination ID, BE (`AA AA AA AA` for all-call) | PTT pressed (0x0800A0D8). Destination = channel TX contact (contact table in external flash 0x5E000 + idx x 21: [0] type 0 private / 1 group / 2 all, [1..4] ID little-endian, [5..20] name), or a dialled number, or the last caller (call-back). Timeout 1000. Just before: PF6 band line set, voice-prompt playback stopped; MCU state 0x20001119 = 3 | (C) |
| **0x06**, byte3 = **0xFF** | same 5 bytes | PTT released (0x0800A084), timeout 1000 | (C) |
| 0x09 | `01` start / `00` stop | emergency alarm key on a DMR channel (0x08010BEC, 0x08014934) | (I) |
| 0x0A | 5 bytes: [0] operation, [1..4] target ID BE (from contact) ; timeout 1000 | side-key remote functions (0x08028BB4): op 1 radio check ("Radio Online/Offline"), 2 remote kill, 3 wake-up (revive), 4 remote stun, 5 remote monitor. Result shown with tick/cross from the reply status | op codes (C via UI strings at 0x08010D60..0x08010E58) |
| 0x05 | `02` | polled while receiving (state 2, 0x0802A5E0); reply payload[0] = signal level, mapped to 0..18 bars as (v-21)/2 | (I: RSSI query) |
| **0x07** | SMS: [0] type 1 private / 9 group / 2 all; [1..4] destination ID BE; [5..] text, max 160 bytes (no length byte, no terminator). Text is raw 8-bit if settings+0x197 = 1, otherwise converted to UTF-16LE (ASCII becomes `cc 00`). Timeout 3000. Reply byte3 = 0 -> "Send OK" | 0x080091CC, called from the SMS screen 0x08021652 (also used with a raw 145-byte payload for over-the-air "Copy(Master)" cloning, 0x080038DE) | (C) |
| 0x42 | `FF` (constant frame, checksum 0000); waits up to 20 ticks for a reply with byte3 = 0 | sent before switching the radio to analog (0x08026166) | (I: "release RF / go idle") |
| 0x25 | `01` | version query (boot) | (C) |

### 3.3 Notifications and replies (C->M), dispatcher 0x0800836C
All frames update the status table (section 1). Specific handling:

| Cmd | Type / byte3 | Payload | Action in stock FW | Status |
|---|---|---|---|---|
| 0x1A | byte3 = 0 | - | "chip ready" after power-up (only waited on) | (C) |
| **0x06** | byte3 = call event code | [0] call type 1/2/4 (stored as 0 private, 1 group, 2 all); [1..4] **destination** ID BE; [5..8] **source** ID BE | event code stored at 0x20001211 and processed in 0x08029F40 (only when on a DMR channel): **0x60** incoming call start -> "Call In: Single/Group/All" screen, PC6 high; **0x61** outgoing call confirmed / "Being Monitored" -> "Call Out" screen; **0x62** and **0x6E** call end handling (0x080156DC); **0x6C** "Connect to repeater failed"; **0x6D** clear call state; **0x6F** RX end (0x08015498: PA13 low, PC6 low); 0x63..0x6B, 0x70..0x74 ignored; 0x75 sets a state. The MCU also injects 0x6F itself when cmd 0x04 p0=3 or cmd 0x59 p0=1 arrives during state 2 | layout (C); for group calls the screen uses bytes 1..4, otherwise bytes 5..8 (C 0x0800DF16), hence dest/source (I) |
| **0x59** | - | [0] 1 = voice audio present, 0 = ended | 1: PA13 high (if enabled by settings+0x354), 500-tick timer, flag 0x20001223; 0: flag cleared, PA13 low | (C) |
| **0x07** | type 0 | - | byte3 = SMS send result (0 OK) stored at 0x20001214 | (C) |
| **0x07** | type 2 | [0] type 1/2/9; [1..4] ID BE; [5] text length; [6..] text (UTF-16LE unless settings+0x197 = 1) | stored as received SMS; if text starts with **0x7E** it is decoded as a position packet (HDLC-flag framed, FCS checked; "Long/Lat", "FCS Check") instead of a text | (C); 0x7E = AX.25/APRS-style GPS packet (I) |
| 0x09 | type 2 | - | "Emergency Alarm" received | (C) |
| 0x0A | type 0 | - | byte3 = result of a remote operation | (C) |
| 0x0A | type 2, byte3 = event | - | **0xA1** "Being Searched" (radio check received); **0xA2** remote kill (if enabled at settings+0x184: marker 0x4444, reboot after 2 s); **0xA3** "Radio Wake Up" (marker 0xABCD); **0xA4** "DMR Remote Stun" (marker 0x3333) | (C) |
| 0x05 | byte3 = 0 | [0] value | signal level (see 0x05 above) | (I) |
| 0x25 | byte3 = 0 | 4 bytes | version | (C) |
| 0x42 | byte3 = 0 | - | sets ready flag 0x20001213 | (C) |
| 0x3E | type byte 0x3E / 0x3F | - | sets / clears flag 0x20001213 | (?) |
| 0x04 | - | [0] = 3 | during state 2 -> local event 0x6F | (?) |
| 0x62 | - | N = 10, byte [9] | printed as 2 decimal digits next to the colour code on the status line | (?) received colour code or slot |

Other opcodes: status stored only.

### 3.4 Not found / not handled by the MCU
- **GPS -> chip**: no command sends NMEA or position data to the HF6853 (?). Position over DMR is carried inside SMS (0x7E packets, RX side identified; TX side not located).
- **Talker alias, dual-slot RX slot indication, RSSI in dBm**: no dedicated opcode identified (?).
- **Encryption on/off** = cmd 0x81 with key index 0 (C); no separate switch.

---

## 4. Typical sequences (all (C) unless marked)

**Enter a DMR channel:** [analog->DMR GPIO switch if needed] -> 0x3E -> 20 ms -> 0x82 -> 0x62 -> (first time only: 0x02, 0x0B, 0x4D, 0x55, 0x5D, 0x0C, 0x49) -> 0x2A -> 0x84 -> 0x81. Each waits up to 100 ticks for its reply.

**Leave DMR for an analog channel (0x08026160):** 0x3E -> 0x42 (wait <= 20) -> 20 ms -> PA13 low -> state flags reset -> analog GPIO switch (section 5).

**Transmit:** PTT -> PF6 band line -> 0x06/0x01 with call type + destination -> chip replies, then notifies 0x06 with event 0x61 -> ... -> PTT release -> 0x06/0xFF -> end event (0x62/0x6E) (I for the event order).

**Receive:** chip sends 0x06 with event 0x60 + IDs -> MCU shows caller, PC6 high -> 0x59 p0=1 -> PA13 (speaker) on -> MCU polls 0x05 for signal bars -> 0x59 p0=0 / event 0x6F -> PA13 low, PC6 low.

---

## 5. Who drives the BK4819 in DMR mode, mode-change GPIO

**The HF6853 drives the BK4819 in DMR mode** (C):
- On entering DMR (0x08028E38 with argument 0): PC6 low; the MCU writes BK4819 register 0x00 = 0x8000 (soft reset) over its bit-banged bus (writer 0x08025558, pins PC7/PC8/PC9); 10 ms; **PC7, PC8, PC9 reconfigured as inputs without pull** (MCU lets go of the bus); PB2 high. Mode flag 0x2000110A = 0.
- The 0x82 frame then hands the HF6853 the RX/TX frequencies in Hz, i.e. the HF6853 programs the BK4819 itself (I, strong).
- On leaving DMR (argument 1): PC7/8/9 back to push-pull outputs (drive strength 2); 20 ms; full BK4819 re-initialisation by the MCU (0x08004924); PB2 low; PC6 high. Mode flag = 1.
- The MCU still drives PF6 (band path) before PTT in DMR mode (C) and the audio lines PC6 / PA13 (section 2).

---

## 6. Timing summary

| Item | Value | Where |
|---|---|---|
| UART | USART3 115200 8N1 | 0x08019602 |
| Wait for chip ready after PF8 high | 3000 ticks, then PF8 low 1000 ms and retry | 0x0800A19E, 0x0800A1CA |
| Default reply timeout | 100 ticks | builders' callers |
| Call start/stop (0x06), remote op (0x0A) | 1000 ticks | 0x08008ED0, 0x08009186 |
| SMS (0x07) | 3000 ticks | 0x080092C2 |
| 0x5D, empty 0x84 | 10 ticks | 0x08008F64, 0x080096AA |
| 0x42 before analog | 20 ticks | 0x08009780 |
| After 0x3E | 20 ms delay before 0x82 / analog switch | 0x0802607C, 0x0802616E |
| BK4819 reset -> bus release | 10 ms | 0x08028E52 |
| Bus reclaim -> BK4819 re-init | 20 ms | 0x08028EA4 |
| Voice-active timer after 0x59 p0=1 | 500 ticks | 0x08008C88 |
| Retries | none (timeouts just fall through), except the power-up loop | |

---

## 7. Firmware-update passthrough and PC debug modes

**"Update DMR Chip" boot mode** (C: 0x080036A4, key code 23 from the power-on key scan 0x08017F28; which physical keys = (?)):
PF8 low, PA14 high (role ?), screen "Update DMR Chip / Please Wait...", backlight on, 200 ms, PF8 high (chip powered up fresh), then an endless loop that copies every byte received on USART6 (PC cable) to USART3 and every byte received on USART3 to USART6 (0x08024414, 0x0802444C). Both UARTs at 115200, so the PC tool talks directly to the HF6853's own bootloader at 115200 (I). The HF6853 update protocol itself is not visible in the MCU code.

**PC monitor / digital debug** (C): boot key code 22 sets flag 0x20001112 -> every byte the MCU sends to the HF6853 is also queued to the PC port, and the USART3 RX ISR mirrors chip bytes to the PC queue (0x0802D036). The PC can also enable this at run time with a CPS frame `34 .. .. 54` or `.. 58` on USART6 (0x080244DC): screen "passthrough enabled / digital debugging in progress" (Chinese strings), PC bytes forwarded to the chip (0x0802E38C path), and a test channel loaded with cmd 0x82 after 0x3E and 0x4C 01, PF6 low (mode 1) or high (mode 2) (0x0802B604).

**USART6 PC protocol, for reference** (C, 0x0802BD74): first byte 0x34 -> 5-byte frame, 0x52 -> 4-byte frame, 0x40 or 0x90..0xA5 -> 1028-byte frame; last byte = 8-bit sum of all previous bytes; MCU answers 0x06 (ACK). 0x34 frames with byte3 0x10 = enter "PC Programming", 0x54/0x58 = debug passthrough mode 1/2, 0xEE = end of programming.

---

## 8. What is still unknown

- Meaning of 0x3E (15 x 0x0F), 0x45 02, 0x48 0F, 0x57 00 00, 0x4C 01, 0x5D payload, and of chip->MCU 0x04, 0x62 (10 bytes), and of event codes 0x62/0x6D/0x6E/0x75 beyond "end / state".
- Whether the chip checks the checksum (constant frames use 0000).
- Exact payload of the 0x06 replies (only byte3 is used) and payload length of 0x06 notifications (only 9 bytes are read).
- Whether the ready frame 0x1A carries a payload.
- Physical keys for boot codes 22 / 23; role of PA14.
- TMR1 clock (tick ~1 ms assumed).
- HF6853 bootloader protocol (pure passthrough on the MCU side).
- Schematic net names for PB2 / PC6 / PA13 / PF8 / PF6 are inferred from behaviour; to be cross-checked with the RT-4D schematic transcription.
