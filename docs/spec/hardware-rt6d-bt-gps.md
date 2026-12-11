<!-- SPDX-License-Identifier: MIT -->
# RT-6D PRO stock firmware V2.09: GPS, Bluetooth and auxiliary serial ports

Source: `upd/fw209.bin` (app image at 0x08002800). All addresses are flash code/data addresses in that image (or SRAM variables 0x2000xxxx). Marking: **(C)** confirmed from code, with the address; **(I)** inferred; **(?)** unknown / open.

Helper scripts used: `re/bt-gps-work/lit.py` (who loads a literal), `rng.py` (disassembly range), `fld.py` (field accesses from a base literal).

---

## 0. Summary table of the serial ports

| Port | Pins | Baud | Function in V2.09 | Evidence |
|---|---|---|---|---|
| USART2 | RX = PA3 (AF7). TX pin PA2 is **not** muxed (PA2 = plain input, pull-up) | runtime, from GPS settings (default index -> 9600) | **GPS receiver (NMEA in, nothing sent)** | ISR 0x0802CEDC parses `$..RMC/GGA/TXT` (C) |
| USART3 | PB10/PB11 (AF7) | 115200 | DMR chip HF6853 (frames start with byte 0x68, see the HF6853 spec) | parser 0x08023980 (C) |
| UART4 (0x40004C00) | **none configured** | **never configured** | Bluetooth module driver (command TX 0x080053D4, RX ISR 0x0802D078) — but the peripheral is never clocked, muxed, initialised or IRQ-enabled by the app | see §2.1 (C) |
| USART6 | PA11/PA12 (AF8) | 256000 / 115200 | PC programming port (CPS frames start 0x34 0x52; see the CPS and HF6853 specs) | (C) cross-check with the HF6853 analysis |

---

## 1. GPS (ATGM336H)

### 1.1 Port, pins, power

| Item | Value | Status |
|---|---|---|
| UART | USART2, receive only | (C) ISR vector 38 = 0x0802CEDD; RX interrupt enabled in init wrapper 0x0802D544 |
| RX pin | PA3, alternate function 7 | (C) mux call 0x080169F4 (GPIOA, pin source 3, AF7); gpio_init 0x080169D6 pins 0x1808 = PA3/PA11/PA12 in mux mode |
| TX pin | none. PA2 is configured input + pull-up (0x08016878) and is used for something else (§3) | (C) |
| Bytes sent to the GPS | **none**. No USART2 transmit call exists (all data-transmit calls target UART4, USART3 or USART6) | (C) calls to 0x0802EBFE |
| Configuration sentences ($PCAS etc.) | none (no such strings, no TX) | (C) |
| Power enable | **PA1, active high**. Set (GPIOA scr = 0x0002) just before USART2 init; cleared (GPIOA clr = 0x0002) when GPS is turned off | (C) boot 0x080174A2-0x080174B6; menu GPS On-off 0x0801359E / 0x080135AE; GPS-screen entry 0x0800F2CE |
| PA1 at boot | output, cleared at GPIO init (0x080168E4), then set at 0x080174A6 if the GPS setting is On | (C) |
| PA1 also cleared together with PA0 in routine 0x08028ED0 (shutdown/reset path) | | (C) 0x08028F56-0x08028F5A |

Order at enable (boot 0x0801749C and menu 0x08013604): PA1 high, then USART2 init at the selected baud, 8 data bits, 1 stop, RX + TX enabled in the peripheral, RX-not-empty interrupt enabled (C). No delay is inserted between power-on and UART init (C).

Disable (0x080174B2, 0x080135AE): PA1 low, USART2 transmitter-enable cleared, RX interrupt disabled, USART2 disabled (C).

### 1.2 Baud rate

GPS settings block at SRAM 0x20003A4B, loaded at boot from external flash offset 0xFE800 (329 bytes) (C, 0x08017232). Byte 0 = GPS On/Off, byte 1 = baud index (C, 0x080135EA-0x08013616).

Index → baud (C, table function 0x08017E2C):

| idx | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 | 9 | other |
|---|---|---|---|---|---|---|---|---|---|---|---|
| baud | 4800 | 9600 | 14400 | 19200 | 38400 | 56000 | 57600 | 115200 | 128000 | 256000 | 9600 |

Menu item "GPS Baudrate" uses the same strings (0x0803683E…). Changing it re-initialises USART2 immediately if GPS is On (C, 0x08013604). Factory default index is in the flash block, not in code (?); the ATGM336H default (9600) = index 1.

### 1.3 Sentence framing (USART2 RX ISR 0x0802CEDC)

| Rule | Status |
|---|---|
| Bytes accumulated in a 100-byte buffer (SRAM 0x2000A75C, length 0x200019B3) | (C) |
| First byte must be `$` (0x24), otherwise the buffer restarts | (C) 0x0802CF18 |
| Length ≥ 100 → restart | (C) 0x0802CF2A |
| End detected when the byte 3 positions before the current end is `*`, i.e. right after the two checksum hex digits (CR/LF are not needed and are not used) | (C) 0x0802CF36 |
| Checksum: XOR of all bytes between `$` and `*` (exclusive), compared with the 2 hex digits after `*`. Mismatch → sentence dropped | (C) 0x08021B18 |
| Sentence type tested on characters 3..5 only (talker ID ignored: GP, GN, BD… all accepted) | (C) |
| Parsing is done inside the ISR | (C) |
| After each handled sentence the 100-byte buffer is zeroed (0x08008054) | (C) |

### 1.4 Sentences and fields used

Field numbering: field 1 = first field after the sentence name.

**RMC** (C, parser 0x08016BF0 with argument 0):

| Field | Use | Status |
|---|---|---|
| 1 UTC time | first 6 chars (hhmmss), right-padded with `0` → 0x200019B5 | (C) |
| 2 status, 3-6 lat/N-S/lon/E-W | **skipped** (position is NOT taken from RMC) | (C) |
| 7 speed over ground (knots) | up to 6 chars → 0x200019C1, converted to integer → 0x200019F8 | (C) |
| 8 course | up to 6 chars → 0x200019C7; an integer is derived from 3 chars of it → 0x200019F6 (exact digit selection unclear) | (C) / (?) |
| 9 date ddmmyy | 6 chars → 0x200019BB | (C) |

Then date/time is split into 2-digit pairs, time-zone offset applied (menu "UTC …" list 0x080368E8), clock struct updated, "time valid" flag set (0x20000A14+1 = 1) (C 0x08016D84; time-zone role I).

**GGA** (C, parser 0x08017C34; flag 0x200019AE = 1 while parsing):

| Field | Use | Status |
|---|---|---|
| 1 time | skipped | (C) |
| 2 latitude ddmm.mmmmm | up to 10 chars, padded with `0`, into the "Lat :" text line (0x2000098D + 5) | (C) |
| 3 N/S | 1 char → 0x2000099C | (C) |
| 4 longitude dddmm.mmmmm | up to 11 chars, padded with `0`, into the "Long:" text line (0x2000097A + 5) | (C) |
| 5 E/W | 1 char → 0x2000098A | (C) |
| 6 fix quality | 1 char → 0x200019B2 | (C) |
| 7 satellites | copied as text → 0x200009C6 (no length limit) | (C) |
| 8 HDOP | skipped | (C) |
| 9 altitude (m) | up to 7 chars, padded `0`, into the "Alti:" line (0x200009A0 + 5) | (C) |

Validity rule: fix quality `1` or `2` → position accepted, converted (0x08006A70, 0x080068CC), "position valid" flag 0x20000A14 = 1, satellite count compared with previous one for display refresh. Any other value (0 or 6) → "invalid" counter (mod 8) and flag 0x20000A16 = 1 (C, 0x08017D96-0x08017E08).

Text formats used for display/APRS (C, strings 0x0800BFB8): `Long:00000.00000E`, `Lat :0000.00000N` — i.e. NMEA ddmm / dddmm with 5 decimals as received (5-decimal minutes = ATGM336H default output).

**TXT** (C, 0x0802CFA0): if the two characters 5 and 4 positions before the end of the buffer are `O`,`K` (end of e.g. `...ANTENNA OK*hh`), a GPS-status colour is set to 0x07E0 (green, RGB565) at 0x20000A12; any other TXT → 0x001F (blue). This is the antenna-status indicator (I: ATGM336H emits `$GPTXT,01,01,01,ANTENNA OK*..` / `ANTENNA OPEN` / `ANTENNA SHORT`).

Other sentences (GSV, GSA, VTG, ZDA…) are ignored (C).

### 1.5 How often position is read

No polling. Every RMC/GGA sentence is parsed as it completes, in the RX interrupt, at whatever rate the module outputs (1 Hz on an ATGM336H default) (C for event-driven parsing; I for 1 Hz).

"GPS Failed" (0x0800648C, 0x080259D8) is shown when the user triggers a GPS-dependent action and the last GGA fix-quality char is neither `1` nor `2` (C, 0x0800609C, 0x08025946). "GPS Data Invalid" is shown when converted fields are empty (C, 0x080061A6).

GPS info screen (mode 6, entry 0x0800F2B8): if the GPS setting is Off and the GPS is not already temporarily powered, it powers PA1 and starts USART2 at the stored baud (C). Side-key function 15 (0x08016B2C) briefly disables USART2 RX interrupt while it draws (C).

---

## 2. Bluetooth

### 2.1 Hardware access in V2.09 — major finding

| Check | Result | Status |
|---|---|---|
| UART4 clock enable (APB1 bit 19, value 0x00400013 for the clock-enable helper 0x0802DD50) | **never called**. Clocks enabled at 0x080238D0: GPIOA-D,F, DMA1, SPI2, SPI3, USART2, USART3, PWC, DAC, TMR2, TMR3, TMR1, ADC1, USART6 | (C) |
| UART4 pin mux | no mux call for any UART4 pin; no direct writes to GPIO MUX registers | (C) all 0x0802E290 calls listed |
| UART4 usart_init / enable | never; the only enable call is **disable** at boot (0x080174E4) | (C) |
| UART4 NVIC (IRQ 52) | not enabled (NVIC setup 0x08021B74-0x08021BBA: 39, 18, 11, 71, 38, 25, 28, 29 only) | (C) |
| Only 3 literals 0x40004C00 in the image: TX byte 0x080053D4, RX ISR 0x0802D078, boot disable 0x080174E2 | | (C) |
| Bluetooth "On-off" setting forced to Off on every boot | settings byte 0x20003C74+0 written 0 at 0x080174D4 | (C) |
| BT power / reset / enable GPIO | **none found**. The On/Off setting drives no pin; it only gates the post-connection setup (0x08029DAC) and a status update (0x0802CAD8) | (C) for absence in code paths examined |

Consequence: in V2.09 the app never brings UART4 up. Sending a BT command polls the UART4 "transmit data buffer empty" flag forever (0x080053E2), which on an unclocked peripheral would never become set. Either the bootloader leaves UART4 configured (bootloader not available: **?**), or the Bluetooth driver is inherited from a sibling model and is non-functional / the module is not fitted on this hardware (I). UART4 pins on the AT32F423 could be PA0/PA1, PC10/PC11 or others: none of these is muxed; PA1 is the GPS power line, PC10/PC11 are pull-up inputs (key lines per context) (C).

**Board check (11 Dec): no Bluetooth module is fitted on the RT-6D PRO.** The driver is a leftover from a sibling model; the explanation "module not fitted" above is the right one.

Everything below describes the driver as written; it is a usable protocol description, not proof that the stock radio exercises it.

### 2.2 Settings (block 0x20003C74, 39 bytes, external flash 0xFE000) (C 0x08017226)

| Offset | Menu item | Values | Effect found |
|---|---|---|---|
| +0x00 | Bluetooth On-off | 0/1 (Off/On) | reset to 0 at boot; gates post-connect setup |
| +0x22 | Bluetooth Mode | 2 values (menu shows the Off/On string list) | none found (?) — strings "Audio"/"Data" exist at 0x08037DC2/0x08037DD3, unreferenced |
| +0x25 | BT MIC Gain | menu range 16 (0x0801FCA0) | sent with command E1, **masked to 3 bits** (0-7) — menu/command mismatch (C) |
| +0x26 | BT SPK Gain | menu range 64 (0x0801FCB6) | sent with command E0, masked to 6 bits (0-63) (C) |
| — | BT Device List | action | starts inquiry (§2.4) |
| — | BT Connect Clear | action | handler not identified (?) |
| — | "BT Data Format" | string only (0x08034DD0) | unreferenced (C) |

### 2.3 Command protocol, MCU → module (UART4 TX)

All commands use an HCI-command-like header: `01 E0 FC <len> <code> <params…>` (indicator 0x01 = HCI command packet, opcode bytes E0 FC = vendor-specific opcode 0xFCE0, `len` = number of bytes after it). No ASCII/AT commands exist in the image (C: no `AT` strings, all templates below are binary).

| Code | Bytes sent | Meaning (from UI context) | Builder / caller | Status |
|---|---|---|---|---|
| 0xF2 | `01 E0 FC 01 F2` | start device search (inquiry); local device list cleared first | 0x080054D4 / "BT Device List" 0x0801FD18 | (C) bytes, (I) meaning |
| 0xF1 | `01 E0 FC 07 F1 a0 a1 a2 a3 a4 a5` | connect to device; a0..a5 = 6-byte address, **least significant octet first** | 0x080053F4 / device list choice "Connect" 0x080142F6 | (C) |
| 0xF4 | `01 E0 FC 07 F4 a0 … a5` | disconnect / forget that device | 0x08005480 / choice "Disconnect" 0x0801430E | (C) bytes, (I) meaning |
| 0xDE | `01 E0 FC 01 DE` | sent once after a link comes up (probably "enter audio/connected mode" or status query) | 0x08005448 / 0x08029DC8 | (C) bytes, (?) meaning |
| 0xE0 | `01 E0 FC 02 E0 vv` | speaker gain, vv = setting & 0x3F | 0x08005580 / 0x08029DD2 | (C) |
| 0xE1 | `01 E0 FC 02 E1 vv` | microphone gain, vv = setting & 0x07 | 0x0800553C / 0x08029DDC | (C) |

Pacing: before each command the driver waits until a countdown (0x20001A24) is 0, sends, then reloads it with 300; the countdown is decremented in the TMR1 interrupt (C 0x080292B2), TMR1 tick ≈ 1 ms (I: prescaler 48, period 976) → **≥ 300 ms between commands** (I for the unit). Several received events also reload the same 300 ms hold-off (C).

Bytes are written one by one, polling TDBE (C 0x080053D4). If flag 0x20001A1A is set, the same command bytes are also copied to USART6 (the PC programming port) (C 0x080053AE) — that flag is never written by the app (§4).

### 2.4 Module → MCU (UART4 RX ISR 0x0802D078)

Receive buffer SRAM 0x2000B89C, index 0x20001A18 (u8). Two frame types are recognised; first byte must be 0x04 or `M`, second byte 0x0E or `A`, otherwise the buffer restarts (C 0x0802D0B0-0x0802D0E4).

**(a) Event frame** (C): `04 0E <len> <code> <data…>`, complete when total length = len + 3. Dispatched on `code` (C, 0x08005208). Before dispatch, if flag 0x20001A1E is set the frame is discarded and the flag cleared (flag never set by the app).

| code | Action in stock firmware | Interpretation |
|---|---|---|
| 0x01 | flag A (0x20001A1D) = 1 | (?) — flag never read elsewhere |
| 0x02 | flag A = 0 | (?) |
| 0x03 | "link up" flag (0x20001A1B) = 1; status-bar refresh flags set; 300 ms hold-off | (I) profile/ACL connected |
| 0x04 | PC5 released (input, no pull); link-up = 0; setup-done = 0; 300 ms hold-off | (I) link lost |
| 0x05 | "connected" flag (0x20001A1C) = 1; popup **"BT Connected!"** (0x0800537C) | (C) |
| 0x06 | connected = 0; setup-done = 0; PC5 released; popup **"BT Disconnected!"** | (C) |
| 0xA3, 0xEA | clear flags A, link-up, connected | (I) reset/idle report |
| 0xF2 | search finished: search timer (0x20001A20) = 0; clear link-up/connected/flag A | (I) inquiry complete |
| 0x53, 0xA5-0xA8, 0xDC-0xF4 (others) | recognised, no action | (C) |

**(b) Search-result line** (C, 0x0802D0E6-0x0802D46A): ASCII line beginning `MA`, ending CR LF, total length ≥ 30:

```
offset: 0 1 2 3 4 5 6 7 8 9 ...                     21 … 26  27 … (len-3)  CR LF
        M A ? ? h h : h h : h h : h h : h h : h h   6 chars   name
```

- Hex pairs at offsets 4-5, 7-8, 10-11, 13-14, 16-17, 19-20 = the 6 address octets, most significant first in text (C). Characters at 2-3, 6, 9, 12, 15, 18 and 21-26 are not checked (C). Likely layout `MAC:xx:xx:xx:xx:xx:xx NAME:<name>\r\n` (I: 2-3 = `C:`, separators `:`, 21-26 = ` NAME:`).
- Name = bytes from offset 27 up to the CR, max 16 kept, rest of the 16-byte field filled with 0xFF (C).
- Stored in a table at 0x2000B7C0, 22 bytes per entry: bytes 0-5 address with the **first text octet in byte 5** (i.e. least significant octet first, as later sent in F1/F4), bytes 6-21 name (C). Max 10 entries (count 0x20001A2C); further lines ignored (C).

### 2.5 Sequences

**Device list / pairing** (C, 0x0801FCCC, 0x08029CF0, 0x080142DA):
1. User opens "BT Device List" (only if 0x2000198F == 0; otherwise the existing list is shown).
2. Search flag 0x20001A1F = 1, search timer 0x20001A20 = 30000 ticks (≈30 s, I), list display cleared, command F2 sent.
3. While searching, the main loop redraws the names from the table; when the timer reaches 0 (event F2 also zeroes it) the search flag is cleared; "No Device" shown if count = 0 (C 0x08029D50-0x08029D72).
4. User picks a device and chooses "Connect" (F1 + address) or "Disconnect" (F4 + address) (strings 0x08037DA0/0x08037DB1).

**After connection** (C, 0x08029DAC, called from the main loop 0x0802D71E): when Bluetooth is On, link-up = 1 and setup-done = 0: PC5 driven low (push-pull output, 0x0802D5FC), command DE, command E0 (speaker gain), command E1 (mic gain), setup-done = 1.

### 2.6 What Bluetooth is used for

- **Audio headset (I, strong):** only audio-related commands exist (mic gain, speaker gain), the scan collects device names for pairing, and the UI talks of connect/disconnect. No data payload ever travels over UART4 in the stock app: no APRS, no programming, no text messages are sent to the module (C: the 6 builders above are the only UART4 senders).
- **No phone-app / PC-programming data link** (C: nothing reads UART4 data beyond the two frame types above; programming is on USART6).
- **Audio routing:** there is no digital audio path (no I2S/SAI/PCM configuration found; SPI2 = external flash, SPI3 = display) (C). Audio must be analog between the module and the radio audio chain (I). The only GPIO tied to the BT state is **PC5**: driven low after a link is set up and during the AFSK/data transmit routine (0x080297A0), released to high-impedance input (no pull) on link loss, disconnect, end of that transmit routine and at boot (C 0x0802D5FC / 0x0802D638). Its role is probably an analog audio switch or mute line (?).
- **No PTT-from-headset handling** found (no event drives transmit) (C for the dispatch table).

### 2.7 Module identification

No identity string, firmware version query, or vendor name exists in the image (C). The protocol (commands `01 E0 FC len code …`, i.e. HCI vendor opcode 0xFCE0 with a one-byte sub-command; events `04 0E len code …`; ASCII `MAC:…` inquiry lines) is the host-UART control format of **Beken BT audio SoCs (BK3254 / BK3266-class "UART controller" firmware)** (I, moderate confidence — based on the 0xFCE0 vendor-opcode framing, not on a name). Physically checking the module marking remains necessary.

---

## 3. USART2 / PA2 / the GPIOA pin set before USART2 init

- USART2 = GPS input only (§1). It is not the programming cable (that is USART6, PA11/PA12) (C).
- The GPIOA pin set just before each USART2 init is **PA1 = GPS power enable, active high** (C: value 0x0002 written to GPIOA set register, address literal 0x40020000 + 0x18, at 0x080174A6, 0x08013612, 0x0800F2D2).
- **PA2** is an input with pull-up (C 0x08016878) read in the **TMR3 interrupt** (vector 29, 0x08029455) when the data modem is in receive mode (C 0x08029530-0x080295E2): the level is sampled each TMR3 tick, the run length between edges is divided by 21 ticks to get a bit count (≤ 8 accepted), bits are shifted into bytes (with a bit-order conversion 0x08010598) and stored into a 1024-byte ring buffer at 0x2000B3C0 (index 0x20001A14). So PA2 carries a **digital NRZ data stream from a demodulator** (APRS/data receive), roughly 21 timer ticks per bit (TMR3 prescaler 4, period 455, I: ≈1200 bit/s) (C for the mechanism, ? for which chip drives PA2).
- In the same ISR, transmit mode toggles **PC2** (GPIOC register offset 0x2C, value 0x04) with half-periods of 5 or 10 ticks per bit and sends 0x7E flags → square-wave AFSK tone generator on PC2 (C 0x08029516, 0x080294C4-0x080294DC; tone interpretation I).
- **PA2 is never analog**: no gpio_init with mode analog includes PA2 (analog pins are PA4/PA5 and PA6/PA7 only, 0x08016A62 / 0x08016A40), and the ADC is configured with channels 6 and 7 only (0x08002DB2, 0x08002DBE) (C).

---

## 4. Forwarding to USART6 (PC programming port)

| Source | Forwarded to USART6? | Condition | Status |
|---|---|---|---|
| USART2 RX (GPS) | **Yes, every received byte**, raw, before any NMEA filtering, one byte at a time (blocking send 0x08022B28) | flag 0x20001128 = 1. Set by menu item **"PC Monitor"** (0x0801363A; on entering, status icons are redrawn and 2 s wait) or by boot key code 14 (0x08003736). Cleared in 0x08028ED0 | (C) |
| UART4 RX (BT) | Yes, every byte, raw | flag 0x20001A1A = 1 — **never written anywhere in the app** (only read at 0x0802D092 and 0x080053AE) | (C) → dead path |
| UART4 TX (BT commands) | mirrored to USART6 | same flag 0x20001A1A → dead | (C) |
| Received data-modem packets (TMR3 path) | yes, via 0x08022B0C, when a separate flag (0x08014E58 literal) is set | outside this report's scope | (C) |
| USART3 | not forwarded; USART3 TX bytes are copied into a 4 KB log buffer 0x200091A0 when 0x20001112 = 1 (boot key 22, which also drives PA14 high) | (C) 0x08008DF8, 0x08003698 |

In "PC Monitor" mode the GPS NMEA is copied to the PC port, so the PC software can watch the GPS (I). Boot key 15 path drives PA13 high, opens USART6 at 256000, waits 500 ms, drives PA13 low (C 0x0800370E) — boot-mode related, not BT/GPS.

---

## 5. Open points

1. Whether the bootloader initialises UART4 (and on which pins) — needs the bootloader or a logic probe on the module's UART pads (?).
2. ~~Whether a Bluetooth module is fitted~~ — answered: none fitted (board check, 11 Dec).
3. Meaning of BT event codes 0x01/0x02 and of command 0xDE; function of "BT Connect Clear", "Bluetooth Mode", "BT Data Format" (?).
4. Role of PC5 (audio switch/mute?) — check on the board (?).
5. Which chip drives PA2 (BK4819 data output, HF6853, or a comparator on the audio path) (?).
6. Factory default of the GPS baud index (in external-flash settings, not in code) (?).
