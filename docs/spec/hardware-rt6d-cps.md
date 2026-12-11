<!-- SPDX-License-Identifier: MIT -->
# Radtel RT-6D PRO — vendor programming software (CPS): protocol and memory map

Source studied: `DMR RT-6D_V2_04_260204.exe` (CPS "V2.04_260204", .NET assembly, internal project "DMR_1_44LCD", namespace "DM550_NOLCD"). Read by static decompilation only; the program was never run, no radio was attached.

Status marks:
- **[C]** confirmed: read directly in the CPS (constant, byte sequence or field).
- **[I]** inferred: follows from what the CPS does, not stated anywhere.
- **[?]** open: unknown or contradictory in the CPS itself.

Conventions in this document: "block" = 1024 bytes. "Block index N" = the 16-bit number sent on the wire. "Image offset" = N × 1024, the offset in the 1 MiB image the CPS keeps in memory. All multi-byte integers are little-endian unless stated otherwise. Text is GBK (the CPS converts UTF-8 ↔ GBK) and padded with 0xFF; on read, a 0xFF byte ends the string.

---

## 1. Serial link

| Item | Value | Status |
|---|---|---|
| Baud rate | 115200 (default), 256000 (option) | [C] |
| Data / parity / stop | 8 / none / 1 (CPS leaves the serial port defaults) | [I] |
| Flow control | none | [I] |
| DTR | asserted (set to on before opening) | [C] |
| RTS | not set (left at default, off) | [I] |
| 256000 baud | the CPS tells the user to power the radio on while holding the **#** key before writing at 256000 baud (shown on the address-book screen) | [C] text; [I] that it applies to every session |
| Timeouts / retries | none: the CPS sends each frame once and waits; a lost frame stalls the session | [C] |

### 1.1 Frames

| Frame | Direction | Bytes | Status |
|---|---|---|---|
| Enter programming | PC → radio | `34 52 05 10 9B` | [C] |
| Leave programming (end of session) | PC → radio | `34 52 05 EE 79` | [C] |
| Acknowledge | radio → PC | `06` (one byte) | [C] |
| Read request | PC → radio | `52 HH LL SS` (4 bytes) | [C] |
| Read reply | radio → PC | `52 HH LL` + 1024 data bytes + `SS` (1028 bytes) | [C] |
| Write frame | PC → radio | `CC HH LL` + 1024 data bytes + `SS` (1028 bytes) | [C] |
| Write accepted | radio → PC | `06` | [C] |
| Error "storage IC capacity mismatch" | radio → PC | `A4` (one byte) | [C] (address-book write only) |
| Error "storage IC capacity limit reached" | radio → PC | `4A` (one byte) | [C] (address-book write only) |

- `HH LL` = 16-bit block index, **big-endian** (high byte first). [C]
- `SS` = checksum = sum of all preceding bytes of the frame, modulo 256 (3 bytes for a read request, 1027 bytes for a 1028-byte frame). [C]
- The enter/leave frames follow the same rule: `34+52+05+10 = 9B`, `34+52+05+EE = 179 → 79`. [C] They read as ASCII "4R", length 05, sub-command (10 = enter, EE = leave), checksum. [I]
- The PC-side receiver accepts only frames starting with `06`, `52`, `A4` or `4A`; any other byte is discarded. A `52` frame is 1028 bytes and is dropped (resynchronised one byte later) if its checksum is wrong. [C]
- The radio echoes the requested block index in the reply header; the CPS does not check the echo except to recognise block 0x0000 and 0x0008. [C]
- No password, key exchange or obfuscation on the wire: plain bytes. [C]

### 1.2 Write command codes (region-relative)

Reads use one command (`52`) with an absolute block index. Writes use one command byte per region, and the index restarts at 0 in each region. [C]

| Command | Region written | Index range | Source in the CPS image | Status |
|---|---|---|---|---|
| `90` | General settings | 0 | block 8 (0x2000) | [C] |
| `91` | Channels 1–1024 | 0–47 | blocks 16–63 | [C] |
| `92` | VFO A/B + second settings area | 0 | block 112 (0x1C000) | [C] |
| `93` | Zones | 0–127 | blocks 120–247 | [C] |
| `94` | Contacts | 0–207 | blocks 376–583 | [C] |
| `95` | Receive talkgroup lists | 0–19 | blocks 792–811 | [C] |
| `96` | Encryption keys | 0–11 | blocks 832–843 | [C] |
| `97` | Short messages | 0–3 | blocks **860–863** (drafts area, see §2 note) | [C] source; [?] destination |
| `98` | Broadcast receiver (FM/SW/MW/LW) channels | 0–3 | blocks 960–963 | [C] |
| `99` | Bluetooth + GPS + APRS + one more block | 0–3 | blocks 1016–1019 | [C] |
| `9A` | Power-on picture | 0–151 | separate 152-block buffer (not in the 1 MiB image) | [C] |
| `A4` | Global address book (DMR ID database) | 0 – up to 28671 | separate buffer | [C] |

That each write command lands at the same flash place the read map shows is [I]; the CPS never reads back after writing. Where `9A` and `A4` land is unknown [?].

---

## 2. Memory map

The CPS keeps a 1 MiB (1 048 576-byte) image. Every region below is read with `52` using block index = image offset / 1024. [C]

| Name in CPS | Image offset (hex) | Block(s) read | Record size × count | Used bytes | Status |
|---|---|---|---|---|---|
| (block 0) | 0x000000 | 0 (read during write handshake only, content discarded) | — | ? | [C] read; [?] content |
| ADDR_CFG | 0x002000 (8192) | 8 | 1024 × 1 | 1024 | [C] |
| ADDR_CH | 0x004000 (16384) | 16–63 | 48 × 1024 channels | 49152 | [C] |
| ADDR_VFO | 0x01C000 (114688) | 112 | 48 × 2 (VFO A, VFO B) | 96 | [C] |
| ADDR_CFG_2 | 0x01C060 (114784) | (inside block 112) | 47 bytes | 47 | [C] |
| ADDR_ZONE | 0x01E000 (122880) | 120–247 | 520 × 250 | 130000 | [C] |
| ADDR_CONTACT | 0x05E000 (385024) | 376–583 | 21 × 10000 | 210000 | [C] |
| ADDR_TGLIST | 0x0C6000 (811008) | 792–811 | 80 × 250 | 20000 | [C] |
| ADDR_ENCRYPT | 0x0D0000 (851968) | 832–843 | 48 × 256 | 12288 | [C] |
| ADDR_SMS_PRESET | 0x0D6000 (876544) | 856–859 | 256 × 16 | 4096 | [C] |
| ADDR_SMS_DRAFT | 0x0D7000 (880640) | 860–887 | 256 × 112 (CPS displays 128) | 28672 | [C] offset; [?] count |
| ADDR_SMS_INBOX | 0x0DE000 (909312) | 888–923 | 256 × 144 (CPS displays 128) | 36864 | [C] offset; [?] count |
| ADDR_SMS_OUTBOX | 0x0E7000 (946176) | 924–959 | 256 × 144 (CPS displays 128) | 36864 | [C] offset; [?] count |
| ADDR_FM | 0x0F0000 (983040) | 960–964 | 48 × 80 | 3840 | [C] |
| (GPS track log) | 0x0F2000 (991232) | 968–1015 (separate "read GPS" action) | 48 × 1000, starting at offset +2 | 48002 | [C] |
| ADDR_BT | 0x0FE000 (1040384) | 1016 | 39 bytes used | 39 | [C] |
| ADDR_GPS | 0x0FE400 (1041408) | 1017 | 329 bytes defined | 329 | [C] |
| ADDR_APRS | 0x0FE800 (1042432) | 1018 | 224 bytes defined | 224 | [C] |
| (unnamed) | 0x0FEC00 | 1019 | read and written back, never decoded | ? | [C] |

Notes:
- Draft area: 128 × 256 bytes from 0x0D7000 would overlap the inbox at 0x0DE000; the gap allows 112 records. [C] arithmetic; [?] true count.
- Write `97` sends blocks 860–863 (first 4 KiB of drafts), not 856–859 (presets) where the CPS stores the 16 preset messages. Either the radio maps `97` to the drafts area, or this is a CPS bug and presets are never written. [?]
- Blocks the CPS **never reads** inside the first 1 MiB: 0–7 (except block 0, read and discarded), 9–15, 64–111, 113–119, 248–375, 584–791, 812–831, 844–855, 965–967, 1020–1023. [C]
- **What the addresses point to.** The 16-bit block index can reach 64 MiB. The address-book write sends up to 28 MiB of data, and the radio can answer "storage IC capacity mismatch" / "storage IC capacity limit reached". So the block index is most likely a 1 KiB page number in the radio's external SPI flash (32 MiB), with the configuration in the first 1 MiB and the address book elsewhere in the same chip. [I] Nothing in the CPS points to the MCU's internal flash or RAM. [I]
- **Full read sequence** (order the CPS uses, 527 replies in total): 8; 16→63; 112; 120→247; 376→583; 792→811; 832→843; 856→955; 960→964; 1016→1019; then the leave frame. [C] (The progress bar maximum is 526.)

---

## 3. Session sequences

### 3.1 Read (download from radio)
1. PC sends `34 52 05 10 9B`. Radio answers `06`. [C]
2. PC sends `52 00 08 5A`. Radio returns block 8 (general settings). [C]
3. PC checks the programming password (§4.1) **itself**. If it does not match, PC sends the leave frame and stops. [C]
4. PC requests each block of the list in §2, one at a time: send `52 HH LL SS`, wait for the 1028-byte reply, store it, request the next one. [C]
5. After block 1019, PC sends `34 52 05 EE 79`. [C]

### 3.2 Write (upload to radio)
1. PC sends `34 52 05 10 9B`. Radio answers `06`. [C]
2. PC sends `52 00 00 52` (read block 0). Radio returns block 0; the CPS ignores its content. [C]
3. PC sends `52 00 08 5A`. Radio returns block 8. Password check as in read. [C]
4. PC builds the new settings block. **Bytes 960–1023 are copied from the block the radio just returned** (they are never taken from the file). Bytes 0–11 = current password, or the new one if the user changes it. Bytes 14–15 forced to `FF`. [C] PC sends `90 00 00` + 1024 bytes + checksum. [C]
5. On each `06`, PC sends the next frame, in this order: `91` ×48, `92` ×1, `93` ×128, `94` ×208, `95` ×20, `96` ×12, `97` ×4, `98` ×4, `99` ×4, then, if "follow program" is ticked, `9A` ×152 (power-on picture). [C]
6. PC sends the leave frame. [C]

Not written by a normal write: SMS inbox/outbox, drafts beyond the first 4 KiB, the GPS track log, blocks 9–15, and every block not in §2. [C]

### 3.3 Power-on picture only
Enter frame, `06`, then `9A 00 00 …` up to index 151, one `06` per frame, then leave frame. [C] No password check in this path. [C]

### 3.4 Global address book (DMR ID database)
Enter frame, then on `06`: `A4 HH LL` + 1024 bytes + checksum, index from 0, one `06` per frame; leave frame at the end. [C]
- Payload stream: a 4-byte **big-endian** total length (payload + 4), then GBK text: for each CSV line after the header, its first 6 comma-separated fields, lines ending with `\n`. The last block is padded with `FF`. [C]
- Maximum 29 360 124 bytes of text (= 28 MiB − 4). [C] The user must sort the CSV by ascending ID or lookups fail (CPS note). [C]
- Radio replies `A4` = storage capacity mismatch, `4A` = capacity limit reached, anything else = communication error. [C]

### 3.5 GPS track log read
Enter frame, `06`, `52 00 08 5A` (password check), then blocks 968→1015 (48 blocks) with `52`, then leave frame. [C]

---

## 4. Record layouts

### 4.1 General settings — block 8 (ADDR_CFG, 1024 bytes)

| Offset | Size | Field | Encoding | Status |
|---|---|---|---|---|
| 0 | 12 | Programming (read/write) password | see below; 12 × `FF` = no password | [C] |
| 12 | 2 | Signature | always `CD AB` | [C] |
| 14 | 2 | — | forced to `FF FF` on write | [C] |
| 16 | 1 | Power-on logo | 0 off, 1 on | [C] |
| 19 | 1 | Power-on tone | index | [C] |
| 20 | 1 | Power-on text display | index | [C] |
| 21 | 2 | Power-on text colour | 16-bit colour, default 0x07E0 | [C] |
| 23 | 2 | Power-on text row | default 160 | [C] |
| 25 | 2 | Power-on text column | default 80 | [C] |
| 27 | 1 | Power-on password enabled | 0 off, 1 on | [C] |
| 28 | 16 | Power-on password | **plain** GBK/ASCII text, FF pad | [C] |
| 44 | 32 | Power-on text | GBK, FF pad | [C] |
| 76 | 16 | Radio name | GBK, FF pad | [C] |
| 92 | 1 | Voice prompt | index | [C] |
| 93 | 1 | Key beep | index | [C] |
| 95 | 1 | Key-lock timer | index | [C] |
| 96 | 1 | constant 1 | — | [C] |
| 97 | 1 | Backlight level | 0–4 | [C] |
| 98 | 1 | LED / backlight timer | index | [C] |
| 99 | 1 | Power-save mode | index | [C] |
| 100 | 1 | Power-save start | number (default 10) | [C] |
| 101 | 1 | Menu timer | index | [C] |
| 103 | 1 | Talkaround | index | [C] |
| 104 | 1 | Alarm type | index | [C] |
| 105 | 1 | Scheduled power-off | 0 off, 1 on | [C] |
| 106 | 4 | Power-off time | seconds since midnight, u32 | [C] |
| 110 | 1 | Scheduled power-on (wake-up) | index | [C] |
| 111 | 4 | Wake-up time | seconds since midnight, u32 | [C] |
| 126 | 1 | TX priority | index | [C] |
| 127 | 1 | constant 0 on write (default 1) | — | [C] |
| 130 | 1 | Channel display colour | index | [C] |
| 142 + 5k (k=0..3) | 5 | Band lock range k: enable (1 byte), start MHz (u16), end MHz (u16) | default 18–1000 MHz | [C] |
| 163 | 1 | Scan mode | index | [C] |
| 164 | 1 | Scan return channel | index | [C] |
| 165 | 1 | Scan dwell | index | [C] |
| 166 | 1 | Scan interval | index | [C] |
| 169 | 1 | Refresh / display update | index | [C] |
| 233 | 1 | constant 5 | — | [C] |
| 234 | 1 | ID digits | 0 = 6 digits, 1 = 8 digits | [C] |
| 256 | 2 | Tone-burst frequency | Hz, default 1750 | [C] |
| 258 | 1 | Analog squelch level | default 4 | [C] |
| 261 | 1 | Analog TX mic gain | number | [C] |
| 262 | 1 | Analog RX speaker gain | number | [C] |
| 267 | 1 | TX start beep | index | [C] |
| 268 | 1 | Roger beep | index | [C] |
| 270 | 2 | (default 0x0296 = 662) | not shown | [C] value; [?] meaning |
| 272 | 1 | Detect range | index | [C] |
| 273 | 1 | Relay delay | index | [C] |
| 275 | 1 | NOAA / weather | index | [C] |
| 276 | 1 | Glitch filter | number | [C] |
| 277 | 1 | Tone timer | number | [C] |
| 384 | 4 | Radio DMR ID | 8-digit packed BCD, little-endian (ID 1234567 → `67 45 23 01`) | [C] |
| 388 | 1 | DMR remote control | index | [C] |
| 389 | 1 | TX noise reduction | number | [C] |
| 390 | 1 | RX noise reduction | number | [C] |
| 391 | 1 | Digital mic gain | number | [C] |
| 392 | 1 | Digital speaker gain | number | [C] |
| 397 | 1 | Call start beep | index | [C] |
| 398 | 1 | Call end beep | index | [C] |
| 399 | 2 | Group call hang time | u16 | [C] |
| 401 | 2 | Private call hang time | u16 | [C] |
| 403 | 1 | Digital squelch level | number | [C] |
| 404 | 1 | Group display | index | [C] |
| 406 | 1 | SMS format | index | [C] |
| 407 | 1 | SMS text encoding | 0 Unicode, 1 GBK | [C] |
| 408 | 1 | Called-party keep time | number | [C] |
| 512–520 | 9 × 1 | DTMF: send delay, send duration, send interval, send mode, send select, display, gain, decode threshold, remote control | index / number | [C] |
| 522 + 16k (k=0..19) | 16 | DTMF code k: bytes 0–13 characters, byte 15 = length (0–14) | ASCII, FF pad | [C] |
| 842 | 1 | Channel direction | index | [C] |
| 843 | 1 | SMS tone | index | [C] |
| 844 | 4 | Scan range start | u32, units of 10 Hz (default 400.125 MHz) | [C] |
| 848 | 4 | Scan range end | u32, units of 10 Hz (default 469.975 MHz) | [C] |
| 852 | 1 | Carrier LED | index | [C] |
| 960 | 64 | **Radio-specific data, never shown, always preserved from the radio** | unknown (all zero in the CPS default) | [C] preserved; [?] content |

Any offset not listed is unused by the CPS. [C]

**Programming password encoding** [C]: the typed text (printable ASCII) is DES-CBC encrypted with key = IV = the ASCII bytes `badworks`, PKCS#7 padding; the ciphertext is Base64-encoded, `+` replaced by `%`; the first 12 characters are stored as ASCII; empty password = 12 × `FF`. The check is done by the CPS, not by the radio: the radio sends block 8 to anyone who sends the enter frame. The CPS also skips the check when the typed password is `707070`. [C] So the programming password does not block a read by another tool. [I]

### 4.2 Second settings area — ADDR_CFG_2 (block 112, offset 96, 47 bytes)

| Offset | Size | Field | Encoding | Status |
|---|---|---|---|---|
| 0 | 1 | Key lock | 0 unlocked, 1 locked | [C] |
| 1 | 1 | Main side | 0 A, 1 B | [C] |
| 2 | 1 | Dual watch | 0 off, 1 on | [C] |
| 3 | 1 | constant 1 | — | [C] |
| 4 | 1 | Scan direction | index | [C] |
| 5 | 1 | Tuning step | 0..20 → 0.01, 0.02, 0.03, 0.05, 0.10, 0.25, 0.50, 1.25, 2.50, 5.00, 6.25, 8.33, 10.0, 12.5, 20.0, 25.0, 50.0, 100 kHz, 500 kHz, 1 MHz, 5 MHz | [C] |
| 8 | 4 | Spectrum centre frequency | u32, 10 Hz units | [C] |
| 12 | 4 | Spectrum step | u32, 10 Hz units (default 100 = 1 kHz) | [C] |
| 16 | 1 | Spectrum RSSI threshold | number (default 80) | [C] |
| 18 | 1 | Broadcast receiver channel | 0-based | [C] |
| 19 | 1 | Broadcast receiver in standby | index | [C] |
| 20 / 21 | 1 / 1 | Work mode A / B | 0 frequency, 1 channel, 2 zone | [C] |
| 22 / 23 | 1 / 1 | Display mode A / B | 0 channel number, 1 frequency | [C] |
| 24 / 25 | 1 / 1 | Zone of A / B | 0-based zone | [C] |
| 26 / 28 | 2 / 2 | Channel of A / B | u16, 0-based | [C] |
| 30 | 1 | Second PTT | index | [C] |
| 31–34 | 4 × 1 | Side key 1 short, 1 long, 2 short, 2 long | function index | [C] |
| 35–36 | 2 × 1 | Alarm key short, long | function index | [C] |
| 37–46 | 10 × 1 | Long press on keys 0–9 | function index | [C] |

### 4.3 Channel record — 48 bytes

Location: channel n (1–1024) at 0x004000 + (n−1) × 48; VFO A at 0x01C000, VFO B at 0x01C030. [C] Empty channel = 48 × `FF`. [C] A written channel starts from 48 × `00` before fields are set. [C]

| Byte | Bits | Field | Values | Status |
|---|---|---|---|---|
| 0 | 7–6 | Channel type | 0 digital, 1 analog (≥2 treated as empty) | [C] |
| 0 | 5–4 | RX/TX limit | 0 RX+TX, 1 RX only, 2 TX only | [C] |
| 0 | 3 | ID used | 0 radio ID, 1 channel ID | [C] |
| 0 | 2 | DMR dual slot | 0 off, 1 on | [C] |
| 0 | 1 | Time slot | 0 TS1, 1 TS2 | [C] |
| 0 | 0 | Promiscuous (digital monitor) | 0 off, 1 on | [C] |
| 1 | 7–4 | Colour code | 0–15 | [C] |
| 1 | 3–0 | Scrambler | 0 off, 1–8 | [C] |
| 2 | 7–6 | TX power | 0 low, 1 high | [C] |
| 2 | 5–0 | TX timeout | 0 off, 1 → 5 s, 2 → 10 s, then index k ≥ 3 → 15 × (k − 2) s (up to 600 s at 42) | [C] |
| 3 | 7 | Scan list | 0 add, 1 skip (as written; the CPS reader looks at bit 6) | [C] writer; [?] which bit the radio uses |
| 3 | 6–5 | TX admit (polite) | 0 always, 1 channel free, 2 colour code free | [C] |
| 3 | 4–3 | Busy lockout | 0 off, 1 on carrier, 2 on wrong tone | [C] |
| 3 | 2–0 | Tail tone elimination | 0 off, 1 55 Hz, 2 120°, 3 180°, 4 240° phase shift | [C] |
| 4 | 7–6 | Bandwidth | 0 wide, 1 narrow | [C] |
| 4 | 5–4 | Demodulation | 0 FM, 1 AM, 2 SSB | [C] |
| 4 | 3–1 | Sub-tone type | 0 normal, 1–3 encrypted sub-tone 1–3, 4 decode only | [C] |
| 4 | 0 | — | unused | [C] |
| 5–8 | u32 | RX frequency | 10 Hz units (435.12500 MHz → 43 512 500) | [C] |
| 9–12 | u32 | TX frequency | 10 Hz units | [C] |
| 13–14 | u16 | RX CTCSS/DCS | see tone encoding | [C] |
| 15–16 | u16 | TX CTCSS/DCS | see tone encoding | [C] |
| 17–18 | u16 | TX contact | contact index (0 = the "all call" entry) | [C] field; [I] meaning of the index |
| 19 | u8 | RX talkgroup list | 0 none, 1–250 = list number | [C] |
| 20–21 | u16 | Encryption key | 0 none, 1–256 = key number | [C] |
| 22–25 | u32 | Channel DMR ID | 8-digit BCD, little-endian | [C] |
| 26–29 | u32 | Mute code | hex value; the CPS always writes byte 29 as 0 | [C] |
| 30–31 | — | unused | — | [C] |
| 32–47 | 16 | Channel name | GBK, FF pad | [C] |

**Tone encoding (u16, little-endian)** [C]: bits 15–12 = type, bits 11–0 = value.
- type 0, value 0 → no tone.
- type 1 → CTCSS, value = frequency in 0.1 Hz (88.5 Hz → 885 → `75 13`).
- type 2 → DCS normal, type 3 → DCS inverted; value = the DCS code read as an octal number (D023 → 0o023 = 19).

### 4.4 Zone record — 520 bytes × 250, at 0x01E000 + z × 520

| Offset | Size | Field | Encoding | Status |
|---|---|---|---|---|
| 0 | 2 | Selected channel for side A | u16, position in the zone's member list | [C] field; [I] meaning |
| 2 | 2 | Selected channel for side B | u16, same | [C] field; [I] meaning |
| 4 | 16 | Zone name | GBK, FF pad (default "Zone-001"…) | [C] |
| 20 | 500 | Members: 250 × u16 | 0-based channel index (0 = channel 1); `FFFF` = empty; packed at the start | [C] |

### 4.5 Contact record — 21 bytes × 10000, at 0x05E000 + c × 21

| Offset | Size | Field | Encoding | Status |
|---|---|---|---|---|
| 0 | 1 | Call type | 0 private, 1 group, 2 all call; ≥3 (FF) = empty | [C] |
| 1 | 4 | DMR ID | 8-digit BCD, little-endian | [C] |
| 5 | 16 | Name | GBK, FF pad | [C] |

Record 0 is fixed: type 2 (all call), ID bytes `AA AA AA AA`, name "All Call". [C]

### 4.6 Receive talkgroup list — 80 bytes × 250, at 0x0C6000 + t × 80

| Offset | Size | Field | Encoding | Status |
|---|---|---|---|---|
| 0 | 16 | List name | GBK, FF pad (default "TG List-001"…) | [C] |
| 16 | 64 | Members: 32 × u16 | contact record index; `FFFF` = empty | [C] field; [I] index base |

### 4.7 Encryption key — 48 bytes × 256, at 0x0D0000 + k × 48

| Offset | Size | Field | Encoding | Status |
|---|---|---|---|---|
| 0 | 1 | Key number | k + 1 | [C] |
| 1 | 1 | Algorithm | 0 ARC, 1 AES-128, 2 AES-256 | [C] |
| 2 | 14 | Name | GBK, FF pad | [C] |
| 16 | 32 | Key | up to 64 hex digits, two per byte, high digit first; missing digits = F | [C] |

### 4.8 Short message — 256 bytes

| Offset | Size | Field | Status |
|---|---|---|---|
| 0 | 1 | Box: 0 preset, 1 draft, 2 inbox, 3 outbox (other = empty) | [C] |
| 1 | 1 | Call type (inbox/outbox): 0 private, 1 group, 2 all | [C] |
| 2 | 4 | Peer DMR ID, 8-digit BCD LE | [C] |
| 6 | 6 | Date/time: YY MM DD hh mm ss, binary | [C] |
| 56 | 160 | Text, GBK, FF pad | [C] |
| 216 | 40 | unused (FF) | [C] |

### 4.9 Broadcast receiver channel — 48 bytes × 80, at 0x0F0000 + f × 48

| Offset | Size | Field | Status |
|---|---|---|---|
| 0 | 1 | Band: 0 FM 64–108 MHz, 1 SW 2–30 MHz, 2 MW 520–1710 kHz, 3 LW 153–279 kHz; empty = all FF | [C] writer; [?] the CPS reader only shows entries whose byte 0 is 0 |
| 1 | 2 | FM frequency, 0.1 MHz units | [C] |
| 3 / 4 / 5 / 6 | 1 each | SW demodulation / step / bandwidth / AGC | [C] (the CPS writes SW AGC to byte 5, over the bandwidth) |
| 7 | 2 | SW BFO offset, value + 32768 | [C] |
| 9 | 2 | SW frequency, kHz | [C] |
| 12 / 13 / 14 / 15 | 1 each | MW demodulation / step / bandwidth / AGC | [C] |
| 16 | 2 | MW BFO offset, value + 32768 | [C] |
| 18 | 2 | MW frequency, kHz | [C] |
| 21 / 22 / 23 / 24 | 1 each | LW demodulation / step / bandwidth / AGC | [C] |
| 25 | 2 | LW BFO offset, value + 32768 | [C] |
| 27 | 2 | LW frequency, kHz | [C] |
| 30 | 16 | Name, GBK, FF pad | [C] |

### 4.10 Bluetooth — block 1016 (ADDR_BT)
The CPS has no Bluetooth screen; it only fills defaults for a new file: byte 0 = 0, bytes 1–32 = device name "RT-6D" (ASCII, FF pad), bytes 33–38 = 0. [C] Meaning of byte 0 (likely on/off) and of 33–38: [?]

### 4.11 GPS settings — block 1017 (ADDR_GPS)

| Offset | Size | Field | Encoding | Status |
|---|---|---|---|---|
| 0 | 1 | GPS | 0 off, 1 on | [C] |
| 1 | 1 | GPS module baud rate | 0..9 → 4800, 9600, 14400, 19200, 38400, 56000, 57600, 115200, 128000, 256000 (default 1 = 9600) | [C] |
| 2 | 1 | Time zone | index | [C] |
| 3 | 1 | Coordinate format | index | [C] |
| 4 | 1 | Track recording | index | [C] |
| 5 | 4 | Recording interval | u32 (default 60) | [C] |
| 9 | 1 | E/W display format | index | [C] |
| 10 / 11 / 12 | 1 each | Speed / distance / altitude units | index | [C] |
| 17 | 1 | Mileage | index | [C] |
| 18 | 1 | Current station | index | [C] |
| 19 | 1 | Movement alarm | index | [C] |
| 20 | 4 | Movement alarm value | u32 | [C] |
| 24 | 1 | Out-of-range call alarm | index | [C] |
| 25 | 4 | Out-of-range value | u32 | [C] |
| 29 + 30 × s (s=0..9) | 30 | Default content per entry, ASCII: "0000000000N" (11) + "00000000000E" (12) + "0000000" (7) | [C] content; [I] fixed station s: latitude, longitude, then 7 digits (maybe altitude). The CPS shows 10 fixed stations but never writes them. |

CPS bug, relevant when comparing a CPS-written radio with a backup: on write, the CPS stores the APRS fields of offsets 21–43 (§4.12) at **GPS** offsets 21–43, and writes the movement-alarm value into the out-of-range value. The read side uses the layout above. [C]

### 4.12 APRS settings — block 1018 (ADDR_APRS), as read by the CPS

| Offset | Size | Field | Status |
|---|---|---|---|
| 0 | 1 | APRS 0 off / 1 on | [C] |
| 1 | 1 | Station position source: 0 GPS, 1–10 fixed station 1–10 | [C] |
| 2 | 1 | RX decode channel: 0 none, 1 A, 2 B, 3 A+B | [C] |
| 3 | 1 | RX gain | [C] |
| 4 | 1 | RX mute | [C] |
| 5 | 1 | Demodulation tone | [C] |
| 6 / 7 | 1 / 1 | Beacon display / save | [C] |
| 8 | 1 | TX channel: 0 A, 1 B, 2 A+B | [C] |
| 11 | 1 | PTT delay | [C] |
| 12 | 1 | TX gain | [C] |
| 13 | 1 | Report voltage | [C] |
| 16 / 17 / 18 / 19 / 20 | 1 each | Star / report mileage / PTT link / send after / timed beacon | [C] |
| 21 | 4 | Beacon interval | [C] reader |
| 25 | 1 | Smart beaconing | [C] |
| 26 / 28 | 2 / 2 | Low / high speed | [C] reader |
| 30 / 34 / 38 | 4 each | Low / medium / high speed intervals | [C] reader |
| 42 | 2 | Turn angle | [C] reader |
| 44 | 7 | Call sign, ASCII, space pad | [C] |
| 51 | 1 | SSID | [C] |
| 52 / 53 | 1 / 1 | Symbol table / symbol | [C] |
| 54 | 128 | Comment, GBK, FF pad | [C] |
| 182 / 183 | 1 / 1 | Mic-E on / Mic-E type | [C] |
| 184 | 6 | Path 1 text (default "Wide1 "), space pad | [C] |
| 190 | 1 | Path 1 hop count | [C] |
| 191 | 6 | Path 2 text (default "Wide2 ") | [C] |
| 197 | 1 | Path 2 hop count | [C] |
| 198 | 1 | Digipeater channel | [C] |
| 199 | 1 | Digipeater 1 setting | [C] |
| 202 | 6 | Digipeater 1 alias | [C] |
| 208 | 1 | Digipeater 2 setting | [C] |
| 209 | 6 | Digipeater 2 alias | [C] |
| 215 | 1 | Report time | [C] |

Offsets 9–10, 14–15 and 200–201: not used by the CPS. The CPS "APRS frequency" list is display-only and not stored. [C]

### 4.13 GPS track log — blocks 968–1015
Record i (0–999) starts at offset 2 + 48 × i. [C] Bytes 0–1 of the area: unknown. [?]

| Offset | Size | Field | Status |
|---|---|---|---|
| 0 | 1 | Fix state (1 or 2; anything else = empty) | [C] |
| 1 | 1 | Time zone index | [C] |
| 2 | 6 | YY MM DD hh mm ss, binary | [C] |
| 8 | 11 | Latitude, ASCII | [C] |
| 19 | 12 | Longitude, ASCII | [C] |
| 31 | 1 | — | [?] |
| 32 | 16 | Name, GBK | [C] |

### 4.14 Power-on picture (write only)
240 × 320 pixels, 16 bits per pixel, **big-endian**. Bit layout from the top bit: blue 5, green 6, red 5. [C] Stored one column after another (x = 0…239); inside a column, from the bottom row upward (the CPS fills 319 of the 320 rows and leaves the last word of each column unset). [C] Total 153 600 bytes in a 152-block (155 648-byte) buffer. [C] The CPS never reads it back; where the radio keeps it is unknown. [?] The screen is likely 240 × 320 portrait. [I]

---

## 5. Calibration

- The CPS reads and writes **no** calibration: no TX power table, squelch thresholds, frequency (crystal) offset, deviation or RSSI table appears in any screen or field. [C]
- No hidden calibration mode, factory menu, key combination or calibration password in the CPS. The only special value is the master programming password `707070`, which only skips the CPS-side password check. [C]
- Two unused error strings, "No Tuning Information!" and "Range Error!", are left in the program. They suggest the code is shared with a factory tuning tool that talks the same kind of protocol. [I]
- Candidate places for calibration or factory data, none confirmed:
  - CFG bytes 960–1023: the only data the CPS deliberately keeps from the radio on every write (never from the file). [C] preserved; [?] content.
  - Blocks 0–7 and 9–15 of the flash, never read for configuration. Block 0 is readable (the radio answers the request during a write). [C] readable; [?] content.
  - The MCU's internal flash, out of reach of this protocol. [?]

---

## 6. Firmware update, DMR chip, Bluetooth, GPS

- **Firmware update**: not in this CPS. No bootloader command, no firmware file handling. [C] The vendor ships a separate updater (`Radtel_6D_Update V2.09_260609 2.exe`, same `assets/` folder), not studied here.
- **DMR chip**: no direct access. Only user settings reach it: radio ID, digital squelch, mic/speaker gains, TX/RX noise reduction, hang times, encryption keys (ARC, AES-128, AES-256), remote control. [C]
- **Bluetooth**: only a 39-byte default block with device name "RT-6D"; no screen. [C]
- **GPS**: on/off, module baud rate (4800–256000), time zone, units, track logging, alarms; track log readable (§3.5, §4.13). [C]
- **Broadcast receiver**: four bands (FM, SW, MW, LW) with AM/SSB-style demodulation, BFO, AGC and bandwidth per band. [C] This points to a dedicated broadcast receiver chip. [I]
- **Address book**: up to 28 MiB of DMR ID database in the radio's storage chip (§3.4). [C]

---

## 7. Can a full backup be made over this protocol?

- **Configuration backup: yes.** The read command needs no password from the radio (the check is done on the PC). Replaying the CPS read sequence (enter frame, `52` for each block in §2, leave frame) gets every user setting, including the preserved CFG bytes 960–1023, the GPS log and the unnamed block 1019. [C]
- **Raw dump of the whole 1 MiB, and beyond**: the read command takes any 16-bit block index, so a tool can *try* blocks 0–1023 (and 1024–32767 for a 32 MiB chip: address book, picture, maybe calibration). The CPS only ever reads block 0 and the blocks in §2; whether the firmware answers other indices, and what it returns, is untested. [?] Test this first, read-only, on a real radio.
- **Restore**: limited. Write commands are tied to regions (§1.2). Nothing in this CPS writes blocks 0–7, 9–15, the gaps, or a given absolute address. Data outside the CPS regions can be read (if the firmware allows) but **cannot be written back** with this protocol. [C] for the CPS; [?] for hidden radio commands.
- **Calibration**: not covered. If it lives in the external flash, a raw dump may capture it but cannot restore it through this protocol. If it lives in the MCU's internal flash, this protocol cannot reach it at all. [?]

### Still unknown
1. Whether the radio answers `52` for blocks the CPS never asks for (1–7, 9–15, the gaps, ≥ 1024).
2. Content of block 0, blocks 1–7 / 9–15 and CFG bytes 960–1023.
3. Where the calibration lives (external flash, MCU internal flash, other).
4. Where commands `9A` (picture) and `A4` (address book) write in the flash.
5. Whether `97` writes the SMS presets (blocks 856–859) or the drafts (860–863).
6. True record counts for SMS drafts, inbox and outbox (CPS shows 128; the gaps allow 112 / 144 / 144).
7. Scan-list bit in the channel record: bit 7 (CPS writer) or bit 6 (CPS reader).
8. Serial framing (8N1) is the .NET default, not stated explicitly.
