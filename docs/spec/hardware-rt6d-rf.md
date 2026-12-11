<!-- SPDX-License-Identifier: MIT -->
# RT-6D PRO stock firmware V2.09 — BK4819 analog radio, dual watch, power management

Source: `upd/fw209.bin` (base 0x08002800). Addresses are code addresses in that image.
Tags: **(C)** confirmed directly from the code at the cited address; **(I)** inferred (reasoning given); **(?)** unknown / guess.
BK4819 register meanings are given from the public BK4819 register map; only the values below are what this firmware writes.
RT-4D schematic net names are quoted where they match behaviour (sister radio, not proof for the RT-6D).

Working scripts: `re/bk4819-work/` (`dis.py` range disassembler, `xref.py` literal-pool xref, `writes.txt` / `reads.txt` = every constant-argument register write/read call).

---

## 1. BK4819 3-wire bus

| Signal | MCU pin | Evidence |
|---|---|---|
| SCK | PC7 | toggled via GPIOC set/clear with mask 0x0080 in the bit loops at 0x0802468C / 0x080246E4 (C) |
| SCN (chip select, active low) | PC8 | cleared (mask 0x0100) at the start of each transaction and set at the end, 0x08025520 / 0x08025540, 0x08025574 / 0x08025590 (C) |
| SDA (bidirectional) | PC9 | driven via set/clear mask 0x0200 in the write loop; read with input-data-bit read of PC9 in the read loop; direction switched by re-initialising PC9 as output (push-pull) or input (no pull) at 0x08024734 (C) |

RT-4D net names SCK4819 / SCN4819 / SDA4819 match (I).

Framing (C, 0x08025508 read, 0x08025558 write):
- Idle: SCN high. Each transaction: TMR1 counter is stopped (TMR1 at 0x40010000, the 1 ms tick that also scans the keypad), SDA set to output, SCK driven low, then SCN driven low.
- Write register: 8 bits = register address (bit 7 = 0), then 16 bits value, MSB first (high byte then low byte). Then SCN high, TMR1 restarted.
- Read register: 8 bits = register address OR 0x80, short delay, SDA switched to input, 16 bits clocked in MSB first, SCN high, TMR1 restarted.
- Write bit timing: SCK low, set SDA, delay D, SCK high (slave latches on rising edge), delay D (C, 0x080246EE–0x08024722).
- Read bit timing: SCK high, sample SDA immediately, delay D, SCK low, delay D (C, 0x080246A0–0x080246D0).
- D = software loop of 20 iterations (routine 0x0802DF7C, roughly 100 CPU cycles; absolute time depends on the core clock, not determined) (C for the count, I for duration).
- SCK is left high after a write and low after a read; SCN high in both cases (C).

---

## 2. BK4819 register programming

### 2.1 Power-on / init sequence (C, routine 0x08004924, reached only from the BK4819 power-on path 0x08028E38 with argument 1)

Before it: PC7/PC8/PC9 set to outputs, 20 ms delay (C, 0x08028E7C–0x08028EA6).

| Order | Reg | Value | Note |
|---|---|---|---|
| 1 | 0x00 | 0x8000 | soft reset |
| – | delay 10 ms | | |
| 2 | 0x00 | 0x0000 | |
| 3 | 0x37 | 0x1D0F | |
| 4 | 0x13 | 0x03BE | AGC gain table (block at 0x08003D40) |
| 5 | 0x12 | 0x037B | |
| 6 | 0x11 | 0x027B | |
| 7 | 0x10 | 0x007A | |
| 8 | 0x14 | 0x0019 | |
| 9 | 0x49 | 0x2A38 | |
| 10 | 0x7B | 0x8420 | |
| 11 | 0x33 | 0x0100 | BK4819 GPIO register: all GPIO outputs low (see §3) |
| 12 | 0x34 | 0x0000 | |
| 13 | 0x35 | 0x0000 | |
| 14 | 0x1E | 0x4C58 | |
| 15 | 0x1F | 0xA656 | |
| 16 | 0x3E | 0xA037 | |
| 17 | 0x7D | 0xE950 | mic sensitivity default (see 2.9) |
| 18 | 0x26 | 0x13A0 | |
| 19 | 0x75 | coef[hdr byte 11] | audio filter coefficients chosen by calibration header (see §4 and table 2.12) |
| 20 | 0x54, 0x55 | pair[hdr byte 10] | |
| 21 | 0x74 | coef[hdr byte 9] | |
| 22 | 0x44, 0x45 | pair[hdr byte 8] | |
| 23 | 0x37 | 0x1F0F | RX on (2.8) |
| – | delay 10 ms | | |
| 24 | 0x30 | 0x0200 | |
| 25 | 0x30 | 0xBFF1 | |
| 26 | 0x71 | 0x0000 | |
| 27 | 0x71 | 0x68DC | scrambler off (2.11) |
| 28 | 0x31 | read-modify-write, bit 1 cleared | scrambler off |
| 29 | 0x47 | 0x6040 | AF output muted (2.10) |
| 30 | 0x31 | bit 2 = 1 if VOX setting (settings byte 0x10D) is non-zero | VOX enable (I, see 2.13) |

After the init: MCU PB2 driven low, PC6 driven high (§5) (C, 0x08028EAE–0x08028EBC).

The AGC block (rows 4–10) is re-written every time the radio returns from TX to RX (C, 0x080047D6).

### 2.2 Frequency (C, 0x08004724)

- The band/calibration selector (0x080179A4, §4) is run with the frequency first.
- Value = frequency in 10 Hz units + calibration offset − 0x8000 (32-bit). Reg 0x38 = low 16 bits, reg 0x39 = high 16 bits.
- Calibration offset = u16 at offset 0 of the current band record (default 0x8000 = no correction) (C).
- Same routine for RX (channel RX frequency) and TX (channel TX frequency) (C, 0x080047F6 / 0x08004E50).
- No register 0x30 toggle on retune by itself; RX path is re-armed by the RX-on sequence (2.8) when needed.

Bands (C, table in 0x080179A4; frequencies in 10 Hz units converted to MHz). "Path" is the flag stored at 0x20001062 that selects VHF (0) or UHF (1) front-end switches (§3):

| Band index | Range (MHz) | Path flag | Cal sub-index base (MHz, steps of 5 MHz) |
|---|---|---|---|
| 0 | 136.000–174.000 | 0 (VHF) | 135 |
| 1 | 400.000–480.000 | 1 (UHF) | 400 |
| 2 | 18.000–64.000 | 0 | 15 |
| 3 | 64.000–136.000 | 0 | 60 |
| 4 | 174.000–240.000 | 0 | 170 |
| 5 | 240.000–320.000 | 1 | 240 |
| 6 | 320.000–400.000 | 1 | 320 |
| 7 | 480.000–560.000 | 1 | 480 |
| 8 | 560.000–660.000 | 1 | 560 |
| 9 | 840.000–920.000 | 1 | 840 |
| 10 | 920.000–1000.000 | 1 | 920 |

Frequencies outside these ranges (below 18 MHz, 660–840 MHz, above 1000 MHz) leave the previous band selection unchanged (C). Boundaries are inclusive on both ends and tested in the order 0,1,2,…,10 (C).

### 2.3 Bandwidth (FM wide / narrow) (C)

Channel byte 4 bits 7:6 (0 = wide, 1 = narrow; I from values):

| Item | Wide (0) | Narrow (1) | Where |
|---|---|---|---|
| Reg 0x43 | 0x3028 | 0x4048 | 0x08003DC4, called from channel select 0x08025FEC |
| Reg 0x40 (TX deviation) | u16 at band record +3 | u16 at band record +10 | 0x08004ED2–0x08004EE2 (default both 0x34E2) |
| Squelch noise / RSSI base | record tables +0x30 / +0x40 | record tables +0x50 / +0x60 | 0x0800487A–0x080048A0 |
| Noise-mute thresholds in RX (2.6) | variable 0x20001xxx at 0x08007DDC | at 0x08007DE0 | 0x08007C8C |

### 2.4 Modulation (RX) (C, 0x08004BCA–0x08004C0E and 0x080048A4)

Channel byte 4 bits 5:4:

| Value | Mode | Reg 0x47 AF selection at audio open | Reg 0x73 bit 4 |
|---|---|---|---|
| 0 | FM | 0x6040 \| (1 << 8) = 0x6140 | cleared (AFC on) |
| 1 | AM | 0x6040 \| (7 << 8) = 0x6740 | cleared |
| 2, 3 | SSB | 0x6040 \| (5 << 8) = 0x6540 | set (AFC off) |

Reg 0x47 always = 0x6040 \| (AF type << 8) (C, 0x08003C2C). AF types used: 0 mute, 1 FM, 2 tone (local tone in RX), 3 beep (tone during TX), 5 SSB, 7 AM (C).
No other SSB/AM-specific registers (IF, 0x3D, AGC changes) are written anywhere (C: complete list of write sites in `writes.txt`). SSB on this firmware is therefore only the AF selector plus AFC off (I).

### 2.5 Squelch thresholds (C, 0x08004788 / 0x08004A40 / 0x08004AD4 / 0x08004768)

Settings base = 0x2000361C (RAM copy of settings). Level L = settings byte 0x102 (0 = squelch open, see 2.6).
x_noise and x_rssi = per-band, per-5 MHz calibration bytes (§4), wide or narrow set.

| Reg | High byte | Low byte |
|---|---|---|
| 0x4F (noise) | x_noise + 2 + Tn[L] | x_noise − 4 + Tn[L] |
| 0x78 (RSSI) | x_rssi + 2 + Tr[L] | x_rssi − 4 + Tr[L] |
| 0x4D (glitch) | 0xA000 + G[k] (whole register) | |
| 0x4E (glitch) | 0x6F00 + G[k] (whole register) | |

- Tn (flash 0x0802EE90, 11 bytes): 0A 0A 09 08 07 06 05 04 03 02 01 (C)
- Tr (flash 0x0802EE9B, 11 bytes): 00 00 02 04 06 0A 10 16 1C 22 26 (C)
- G (flash 0x0802EE85, 11 bytes): 1E 32 46 5A 6E 82 96 AA BE D2 FF, index k = settings byte 0x114 modulo 11 (C). Meaning of byte 0x114 (?).

### 2.6 Squelch decision loop (C, 0x08007B08, called by the main loop every 4 ticks of the ~1 ms tick, §7.5)

- Open/closed bit = reg 0x0C bit 1; forced "open" if L = 0 or monitor flag (0x20001114) set (C, 0x08004CD8).
- Idle (radio state 0x20001118 = 0): 6 consecutive "open" polls (counter > 5) → audio-open handler 0x0800CE88. With 4 ms polling this is ≈ 24 ms (I).
- Receiving (state 2): 11 consecutive "closed" polls (counter > 10, ≈ 44 ms) → close handler 0x080149B0 (C).
- While receiving with no CTCSS/DCS and settings byte 0x116 ≠ 0: noise from reg 0x65 (low 7 bits) is compared with a per-bandwidth threshold; above → AF muted (reg 0x47 = 0x6040); below threshold − 10 → AF FM again (noise-tail mute) (C, 0x08007C54–0x08007CF8).
- S-meter: RSSI = reg 0x67 & 0x1FF, divided by 2; value shown = 167 − RSSI/2 (clamped at 0) and a 36-step bar table at 0x08007D80 (C).
- Tone-detect results (reg 0x0C bits 15..10, routine 0x08003FE0) close the audio on a tail/mismatch indication (C, 0x08007668).

### 2.7 CTCSS / DCS (C)

Encode/decode share regs 0x51 / 0x07 / 0x08 (routine 0x08003F24 normal codes, 0x080040F0 raw 24-bit code):

| Mode | Reg 0x51 | Reg 0x07 | Reg 0x08 |
|---|---|---|---|
| none | 0x0000 | – | – |
| CTCSS f (0.1 Hz units) | 0x9041 | (f × 413 / 200) & 0x1FFF | – |
| DCS normal | 0x802A | 0x0AD7 | (codeword & 0xFFF), then 0x8000 \| (codeword >> 12) |
| DCS inverted | 0xA02A | 0x0AD7 | same |
| raw 24-bit code (channel u32 at +26) | 0x802A, bit 11 set if bit 24 of the u32 set | 0x0AD7 | low 12 bits, then 0x8000 \| bits 23:12 |

Codeword = 23-bit Golay word computed from the octal code by 0x0800B5B4 (normal / inverted variant chosen by channel byte 4 bits 3:1 = 1 or 3) (C call, I for Golay).
RX programs the RX tone into the same registers (channel +13/+14), TX programs the TX tone (channel +15/+16) (C, 0x08004808 / 0x08004E62).

Squelch-tail elimination at TX end (C, 0x08005000, waits 250 ms after programming):
- reg 0x51 = 0x9040, then either reg 0x07 = 0x046F (55 Hz tone burst) or reg 0x52 = 0xA28F / 0xC28F / 0xE28F (phase shift 120°/180°/240°) or 0x823F, depending on channel byte 3 bits 2:0 and the TX tone type.

CTCSS/DCS scan helper: reg 0x51 = 0x0300, 200 ms, RX on; then up to 1000 polls of 1 ms reading reg 0x69/0x6A (DCS) and reg 0x68 (CTCSS, f = value × 200 / 413) (C, 0x08003F0C, 0x08003DE4).

### 2.8 RX enable / TX enable / sleep (C)

| Action | Sequence | Address |
|---|---|---|
| RX on | 0x37 = 0x1F0F, 10 ms, 0x30 = 0x0200, 0x30 = 0xBFF1 | 0x08004B14 |
| TX on | 0x37 = 0x1D0F, 10 ms, 0x52 = 0x028F, 0x30 = 0x0200, 0x30 = 0xC1FE (voice) or 0xC3FA (tone / DTMF transmit) | 0x08004DDC |
| Tone on (TX) | 0x70 = (0x70 & 0xFF) \| 0xC000, 0x30 = 0xC3FA, AF = 3 | 0x08005090(1,1) |
| Tone on (RX, local) | 0x70 = … \| 0xC000, 0x30 = 0x0302, AF = 2 | 0x08005090(0,1) |
| Tone off | 0x70 bit 15 cleared; 0x30 = 0xC1FE (TX) or 0xBFF1 (RX) | 0x08005090(x,0) |
| Sleep (power save, power-off) | all BK GPIO path bits off (§3), 0x30 = 0x0000, 0x37 = 0x1D00 | 0x08004DA4 |
| Wake | RX on, restore RX band GPIO, 10 ms | 0x080051C0 |
| Hard off (DMR channel selected) | MCU PC6 low, 0x00 = 0x8000, PC7/8/9 → inputs (high-Z), MCU PB2 high | 0x08028E38(0) |

### 2.9 Mic gain (C)

Reg 0x7D = 0xE940 + settings byte 0x105 (0x08004A04, applied at every TX start). Init default 0xE950.

### 2.10 AF output gain (volume) (C, 0x08005164)

Reg 0x48 = 0xB00F \| (volume << 4) at audio open, volume = settings byte 0x106 (0x08004BB4–0x08004BC6). For tones/DTMF sidetone reg 0x48 = 0xB32A (0x08028C34).
Chip-revision quirk: reg 0x01 is read first; if it reads 2, 3, 6 or 7 and the low nibble of the value is > 3, the value is reduced by 3 before writing (C).

### 2.11 Scrambler, compander, VOX (C)

- Scrambler: reg 0x71 = 0x68DC + 1032 × n, reg 0x31 bit 1 = (n ≠ 0); n = channel byte 1 low nibble (0x08004D0C).
- Compander: reg 0x31 bit 3 is only ever cleared; reg 0x28 = 0x6B38, reg 0x29 = 0xAB40 written on channel select (0x080040B4). Compander never enabled (C).
- VOX: reg 0x31 bit 2 = (settings 0x10D ≠ 0). VOX detector reads reg 0x64 >> 4 against settings 0x10E (on) and 0x10E + 10; 8 consecutive 10 ms polls above → TX; VOX hang time = settings 0x10F × 100 polls (0x0802AF94, 0x08005100).

### 2.12 Audio filter coefficient tables (C, 0x08003C50)

Two-register sets (0x44/0x45 when first arg = 1, 0x54/0x55 when 0), index 0..6, other = default:

| idx | 0 | 1 | 2 | 3 | 4 | 5 | 6 | other |
|---|---|---|---|---|---|---|---|---|
| first reg | 0x8BD7 | 0x8AED | 0x8A96 | 0x8908 | 0x8DDE | 0x8EB3 | 0x8F88 | 0x8BE3 |
| second reg | 0x3507 | 0x35E1 | 0x3606 | 0x3779 | 0x335A | 0x32BA | 0x3201 | 0x352D |

Single register (0x74 when first arg = 1, 0x75 when 0), index 0..4: 0xE61C, 0xDF22, 0xD42D, 0xCC35, 0xFA02; other 0xF50B.
At audio open reg 0x75 is rewritten with index 4 when the scrambler is on, else with calibration header byte 11 (C, 0x08004B7C). Exact acoustic meaning (high-pass / response shaping) (I).

### 2.13 DTMF (C)

Transmit (string routine 0x08004430): characters '0'–'9' → 0–9, 'A'–'D' → 10–13, '*' → 14, '#' → 15.
- Start: tone mode on (reg 0x48 = 0xB32A, 0x08005090(1,1)), MCU PC6 low (speaker on), 30 ms.
- Per digit (0x08004410): decoder table (below) re-written, reg 0x71/0x72 = tone pair, hold (settings 0x201 + 3) × 10 ms, then reg 0x24 = 0, reg 0x70 = 0; gap (settings 0x202 + 3) × 10 ms.
- End (0x08008098): reg 0x71 = 0, tone off, PC6 high unless receiving.

| Digit | 0x71 | 0x72 | | Digit | 0x71 | 0x72 |
|---|---|---|---|---|---|---|
| 0 | 0x25F3 | 0x35E1 | | 8 | 0x225C | 0x35E1 |
| 1 | 0x1C1C | 0x30C2 | | 9 | 0x225C | 0x3B91 |
| 2 | 0x1C1C | 0x35E1 | | A | 0x1C1C | 0x41DC |
| 3 | 0x1C1C | 0x3B91 | | B | 0x1F0E | 0x41DC |
| 4 | 0x1F0E | 0x30C2 | | C | 0x225C | 0x41DC |
| 5 | 0x1F0E | 0x35E1 | | D | 0x25F3 | 0x41DC |
| 6 | 0x1F0E | 0x3B91 | | * | 0x25F3 | 0x30C2 |
| 7 | 0x225C | 0x30C2 | | # | 0x25F3 | 0x3B91 |

(value ≈ f × 10.32; 697/770/852/941 and 1209/1336/1477/1633 Hz) (I for the factor)

Decoder setup (0x0800430C): reg 0x09 written 16 times: 0x006F, 0x106B, 0x2067, 0x3062, 0x4050, 0x5047, 0x603A, 0x702C, 0x8041, 0x9037, 0xA025, 0xB017, 0xC0E4, 0xD0CB, 0xE0B5, 0xF09F; reg 0x21 = 0x06D8; reg 0x24 = 0x807E \| (settings 0x207 << 7); reg 0x70 = v × 0x0101 with v = settings 0x206 + 0x80 (tone 1 and tone 2 enable + gain).

FSK 1200 (used for IDs / remote functions; I):
- RX enable at squelch open (0x08004668(1)): 0x70 = 0x00E0, 0x72 = 0x3065, 0x58 = 0x37C3, 0x5C = 0x5665, 0x5D = 0x0F00; off: 0x70 = 0, 0x58 = 0.
- RX arm (0x0800455C): 0x3F = 0x2800, 0x59 = 0x4028, 0x59 = 0x3028; then DTMF decoder enabled if the channel scrambler nibble is 0, else DTMF off.
- TX of 16 bytes (0x080045D8): 0x3F = 0x8000, 0x59 = 0x8028, 0x59 = 0x0028, 8 words to 0x5F, 0x59 = 0x2828, poll reg 0x0C bit 0 up to 200 × 5 ms, 0x02 = 0.
- Off (0x08004540): 0x3F = 0, 0x59 = 0x0028, 0x30 = 0.

---

## 3. RF switching and TX power

### 3.1 BK4819 GPIO lines (reg 0x33 low byte, bit = 0x40 >> GPIOn) (C for the bits, I for the mapping via the RT-4D schematic)

| Reg 0x33 bit | BK4819 GPIO | RT-4D net | Driven by firmware |
|---|---|---|---|
| bit 6 | GPIO0 | DCS-DET (input) | never set |
| bit 5 (0x20) | GPIO1 | U-TXPOWER-EN | TX on UHF path (0x08004F88) |
| bit 4 (0x10) | GPIO2 | URX POWER-EN | RX on UHF path (0x08004C60) |
| bit 3 (0x08) | GPIO3 | APC POWER-EN | TX on any band (0x08003D88) |
| bit 2 (0x04) | GPIO4 | V-TXPOWER-EN | TX on VHF path (0x08004FC4) |
| bit 1 (0x02) | GPIO5 | VRX POWER-EN | RX on VHF path (0x08004C9C) |

The firmware behaviour (RX lines toggled at RX tune, TX lines at TX start, path flag 1 → "U" lines) is fully consistent with the RT-4D names (I).
Reg 0x33 high byte = 0x01 from init, never changed (C).

### 3.2 MCU-side RF line

| Pin | Behaviour | Role |
|---|---|---|
| PF6 | at TX start: low if path flag = 1 (UHF), high if 0 (VHF) (C, 0x08004F04–0x08004F24); also set by DMR TX start (0x0800A0F0) and a DMR band routine (0x0802B638) | VHF/UHF TX output switch, matches RT-4D "UV APCOUT-SW" (I) |

APC: power is set only through BK4819 reg 0x36 (PA bias); no DAC write is made for TX power (DAC channel 1 = backlight, channel 2 = MCU audio/beep, §5) (C).

### 3.3 RX tune sequence (C, 0x08004788)

1. If previous state was TX (0x20001118 = 3): MCU PA14 low; squelch-tail burst (2.7) with 250 ms wait; GPIO1 off, GPIO4 off, GPIO3 off; reg 0x36 = 0x007F (bias 0, PA off); 20 ms.
2. If state > 0: AGC block re-written; AF muted (0x47 = 0x6040).
3. Frequency (2.2) from channel RX frequency (+5).
4. RX tone (2.7).
5. Glitch thresholds (0x4D/0x4E), noise (0x4F), RSSI (0x78) (2.5).
6. AFC (0x73 bit 4) per modulation.
7. RX on (0x37 = 0x1F0F, 10 ms, 0x30 = 0x0200, 0x30 = 0xBFF1).
8. RX path: UHF → GPIO2 on, GPIO5 off; VHF → GPIO2 off, GPIO5 on.
9. State = 0.

### 3.4 TX start sequence (C, caller 0x0800D030, radio part 0x08004E20)

1. MCU PA13 low, PA14 high (TX LED, I). MCU beep generator stopped (TMR2 counter off, DAC channel 2 data = 0, DAC channel 2 disabled) (0x08028C74 / 0x08028CC0 / 0x08028C9C).
2. GPIO2 off, GPIO5 off (RX paths off).
3. AF selector = 3 if a tone/DTMF transmission is pending, else 1.
4. Frequency = channel TX frequency (+9), with band calibration.
5. TX tone (CTCSS/DCS) programmed.
6. Scrambler.
7. Reg 0x7D mic gain.
8. Reg 0x40 deviation from calibration (wide or narrow).
9. Reg 0x73 bit 4 cleared.
10. TX on: 0x37 = 0x1D0F, **10 ms**, 0x52 = 0x028F, 0x30 = 0x0200, 0x30 = 0xC1FE (or 0xC3FA).
11. UHF: GPIO1 on, PF6 low. VHF: GPIO4 on, PF6 high.
12. GPIO3 (APC power) on.
13. Reg 0x36 = PA bias for the selected power level (3.5).
14. State 0x20001118 = 3.

No delay other than the 10 ms of step 10 (C).

### 3.5 TX power (C, 0x08004A80 and 0x08004F2C)

- Reg 0x36 = ((b & 0x3F) << 10) \| 0x7F \| (b ≠ 0 ? 0x80 : 0). b = PA bias byte.
- Channel byte 2 bits 7:6 = 1 → b from calibration table +0x10 (variable 0x2000105C); otherwise from table +0x20 (0x2000105D).
- Only two power levels exist ("Power: High" / "Power: Low" strings at 0x08010A20 / 0x08010A34). Table +0x10 holds the larger values (≈0x29–0x3C), so bits 7:6 = 1 is High (I).

---

## 4. Calibration

### 4.1 Location (C, 0x08019070 and 0x080179A4)

Three candidate sources, tried in order; the first whose byte 0 = 0x9A is used, and the chosen source index is kept at 0x200011D1:

| Source | Header (32 bytes) | Band records |
|---|---|---|
| 0 | external SPI flash 0x000000 | 0x000020 + band × 0x70 |
| 1 | external SPI flash 0x001000 | 0x001020 + band × 0x70 |
| 2 (fallback, factory default) | internal flash 0x08030E24 | 0x08030E44 + band × 0x70 |

External flash read routine = 0x0802E7CC (SPI2, CS = PB12) (C). Header goes to RAM 0x2000317C, current band record to 0x2000319C (re-read only when the band index changes, 0x08017B24).

### 4.2 Header layout (32 bytes)

| Offset | Default (internal) | Use |
|---|---|---|
| 0 | 0x9A | validity marker (C) |
| 1 | 0x00 | (?) |
| 2–7 | 37 A0 38 6B 40 AB | not read by the RF code. Same values as the hard-coded reg 0x3E = 0xA037, 0x28 = 0x6B38, 0x29 = 0xAB40 (I) |
| 8 | 0x06 | index for reg 0x44/0x45 (C) |
| 9 | 0x00 | index for reg 0x74 (C) |
| 10 | 0x06 | index for reg 0x54/0x55 (C) |
| 11 | 0x04 | index for reg 0x75 (C) |
| 12–31 | 0A 00 05 00 3A 3C 3F 41 44 47 4A 4B 4C 4D 4E 4F 50 51 52 80 | not referenced via this buffer (?) |

### 4.3 Band record layout (0x70 bytes; index into the 16-byte tables = (f − band base) / 5 MHz, clamped to 15)

| Offset | Size | Use |
|---|---|---|
| +0x00 | u16 LE | frequency correction, 10 Hz units, biased by 0x8000 (applied to RX and TX) (C) |
| +0x02 | u8 | (?) default 0x12 |
| +0x03 | u16 LE | reg 0x40 value, wide (C) — default 0x34E2 |
| +0x05..+0x08 | 4 bytes | (?) default 40 2A 4F B3 |
| +0x09 | u8 | (?) |
| +0x0A | u16 LE | reg 0x40 value, narrow (C) — default 0x34E2 |
| +0x0C..+0x0F | | (?) |
| +0x10 | 16 × u8 | PA bias, High power (C use, I for "High") |
| +0x20 | 16 × u8 | PA bias, Low power |
| +0x30 | 16 × u8 | noise squelch base, wide (reg 0x4F) |
| +0x40 | 16 × u8 | RSSI squelch base, wide (reg 0x78) |
| +0x50 | 16 × u8 | noise squelch base, narrow |
| +0x60 | 16 × u8 | RSSI squelch base, narrow |

Default (internal 0x08030E24) frequency-correction words: band 0 0x8000, band 1 0x8032 (+500 Hz), band 2 0x800A, band 6 0x801E, others 0x8000. Default band 0 High bias table: 2B 2B 29 29 29 2A 2B 2B 37 37 37 37 37 37 37 37; Low: 14 14 14 14 14 15 16 17 19 …; band 1 High 2E 2D 2C 2C …, Low 1C 1B 1A 19 18 17 17 17 17 16 … (C, dump in this session). A real radio's values are in its external flash, not in the firmware.

No battery-voltage or crystal-trim (reg 0x3B/0x3C) calibration is applied; crystal error is handled only by the per-band frequency offset (C: no writes to 0x3B/0x3C).

---

## 5. Audio routing and other MCU GPIOs

| Pin | Behaviour | Role |
|---|---|---|
| PC6 | low at squelch open (0x0800CF22) and at DTMF/tone start (0x08028C44); high at squelch close (0x08014A26), at tone end unless receiving (0x080080B6), after BK4819 init; low when BK4819 is switched off for DMR | speaker amplifier mute, high = muted; RT-4D "AF MUTE4898" (I) |
| PB2 | high when BK4819 is shut down for a DMR channel (0x08028E76), low after BK4819 init (0x08028EB4); low at boot | analog/digital selector, RT-4D "DIG/ANA-SW" or "DIG/ANA AF-SW" (I). Not the BK4819 supply: BK4819 is initialised while PB2 is still high (C) |
| PC4 | set after a short delay by the 1 ms tick when UI/audio flags are pending (0x0801D3BA) and by the FM-broadcast receiver tune (0x08016202); only cleared at boot | audio amplifier supply enable (?) |
| PA13 | high at squelch open, low at close and TX start | RX (green) LED (I) |
| PA14 | high at TX start, low at TX end; also blinked around some serial work (0x08002EE2) | TX (red) LED (I). RT-4D names put RX-LED on the SWCLK pin; on this radio usage is the other way round (I) |
| PA4 (DAC ch1, 8-bit data reg 0x40007410) | level table 0x46, 0x4B, 0x50, 0x55, 0xFF chosen by settings byte 0x61 (0x08026818); 0 at backlight timeout (0x0802B94A) and at power-off | LCD backlight brightness (I, strong) |
| PA5 (DAC ch2, 8-bit data reg 0x4000741C) | fed by TMR2 interrupt; TMR2 period 500 × prescaler 12 | MCU tone/beep/voice output (440, 740, 1628 Hz beeps via 0x080058AC); 8 kHz sample rate if timer clock = 48 MHz (I). RT-4D "TONE" net (I) |
| PF8 | at boot pulsed high, then low/high retried every 1 s until the DMR chip answers (0x0800A184); low at power-off | DMR chip power / reset, RT-4D "DIG POWER-EN" (I) |
| PB7, PB8, PB1 | bit-banged 2-wire bus and enable for the FM broadcast receiver (tune routine 0x08016160, 76–108 MHz) | RT-4D "SCK1080/SDA1080/FM POWER-EN" (I). Not part of the BK4819 path |
| PB0, PB4, PB6, PC15 | driven low one at a time by the 1 ms tick (0x08026648) | keypad scan outputs (I) |
| PA0, PC2, TMR3 | PA0 high + TMR3 on at squelch open when a special condition is met (0x0800CF98); TMR3 interrupt toggles PC2 | (?) alert/vibrate/tone; not needed for basic FM |
| PA1, PF0 | not in the radio path | see other reports (?) |

AF source in analog mode is always the BK4819 (reg 0x47); during DMR the BK4819 is held in reset and audio comes from the DMR chip (I).

---

## 6. Dual watch ("Dual Standby") and TX priority

Settings: Dual Standby flag = byte 0x20003A1C + 2 (menu 0x08010794); active (selected) VFO index = 0x20003A1C + 1; currently tuned index = 0x2000110B; TX Priority = settings byte 0x7E (0 Edit, 1 Busy; menu 0x080107E2) (C).

Task 0x0802C244, run every 10 ticks (≈10 ms) by the main loop (C):
1. Runs only when nothing else is active: radio state 0x20001118 = 0 (not receiving, not TX), DMR state 0x20001119 = 0, no scan / menu / alarm / FM / DTMF activity (a dozen flags tested) (C).
2. If Dual Standby off and power save off → counters cleared, return.
3. Idle counter 0x20001184 (10 ms units) is incremented until counter / 100 ≥ settings 0x64 (seconds); with Dual Standby off nothing more happens until then.
4. Dwell counter 0x2000113A is incremented each run; nothing happens until it reaches the dwell limit 0x200011BE.
5. Dual Standby on: tuned index toggled 0 ↔ 1 and the channel selected via 0x08003414 → 0x0802602C (full channel setup). New dwell limit:
   - **20 runs ≈ 200 ms** if the new channel is analog,
   - **80 runs ≈ 800 ms** if the new channel is DMR (C, 0x0802C3BA–0x0802C3F8).
6. Switching analog ↔ analog: only a retune (bandwidth reg 0x43, compander regs, RX tune §3.3) (C, 0x08025FD0).
   Switching to a DMR channel: BK4819 shut down (§2.8 "hard off"), DMR chip configured (0x08009354 and following). Switching back to analog: DMR chip stopped, 20 ms, BK4819 re-powered and fully re-initialised (§2.1) (C, 0x0802606A–0x08026194).
7. During the dwell the normal squelch poll (2.6, every 4 ms) keeps running on an analog channel; if the squelch opens (≈24 ms debounce) the radio state becomes 2 and the task stops switching, so the radio stays on that channel (C).
   On a DMR channel the DMR chip does the detection; any DMR activity sets 0x20001119 and blocks the switch (C for the blocking, I for the chip doing sync detection; the DMR request protocol is in the HF6853 report).
8. When the received signal ends (close handler 0x080149B0): if Dual Standby is off and the tuned channel differs from the active one, the active channel is re-selected; with Dual Standby on, alternation simply resumes (C, 0x08014A64–0x08014A7A).

TX Priority (C, 0x0800CF3E): at squelch open, if settings 0x7E = 1 ("Busy") and the active index differs from the tuned (receiving) one, the active index is set to the receiving channel, so PTT transmits on the channel just heard. With "Edit" the active index is not changed (TX on the selected channel) (I for PTT target, C for the index change).

---

## 7. Power management

### 7.1 Battery measurement (C, 0x08002D64 ADC init, 0x08016E80 read, 0x0802A138 check)

- ADC1 scan of channel 6 (PA6) then channel 7 (PA7), DMA into RAM 0x200010C4; triggered on demand, waits up to 20 ms for completion.
- Battery value = raw(PA7) × 3 / 51 (= raw / 17), stored at 0x200010DE. Interpreted as 0.1 V units (I: thresholds 5.8–6.4 V suit a 2-cell pack; implies ≈ 7.3:1 divider with a 3.3 V reference (I)).
- Checked once per second (1000-tick slot of the main loop):

| State (0x20001162) | Condition | Action |
|---|---|---|
| 0 normal | value ≤ 63 (6.3 V) | state 1, "Please Charge!" message immediately |
| 1 low | value ≥ 64 | back to 0 |
| 1 low | value ≤ 60 (6.0 V) | flag bit 0 of 0x2000111A set, state 2 |
| 2 very low | value ≥ 64 | back to 0 |
| 2 very low | value ≤ 58 (5.8 V) | power-off routine 0x08028ED0, then the CPU loops forever |

In states 1 and 2 the "Please Charge!" message repeats every 30 s. Battery bar level from 0x08017032 (C). Use of flag bit 0 (TX inhibit?) (?).
- PA6 raw value with PF1 input: PF1 low → code 24; else raw < 1885 → 23, < 3277 → 22, else 0xFF (0x08018F74). Charger / accessory detection (?).

### 7.2 Power save (C, same task 0x0802C244)

Settings byte 0x63 = save ratio N (0 = off), byte 0x64 = idle delay before saving (seconds).
Only on an **analog** active channel with Dual Standby off, after the idle delay:
- sleep: BK4819 sleep (§2.8) for N × 20 runs = **N × 200 ms**,
- wake: RX on + RX band GPIO + 10 ms, listen for **200 ms** (20 runs), then sleep again.
No power save on a DMR channel (C). The MCU itself never sleeps: there is no WFI/WFE instruction in the image (C); the 1 ms tick keeps running.

### 7.3 Backlight (C, 0x0802B914, 1 Hz)

Brightness = DAC ch1 level from settings byte 0x61 (5 levels). Timeout = settings byte 0x62 mapped by 0x08019044: 0 → never, 1 → 5 s, 2 → 10 s, 3 → 15 s, n ≥ 4 → (n − 2) × 15 s. On timeout DAC ch1 data = 0.

### 7.4 Power-off routine (C, 0x08028ED0)

PA13, PA14 low; FM receiver off if active; screen cleared; "power off" text; DAC ch1 = backlight level; PF8 low (DMR chip off); BK4819 re-initialised then all BK GPIO path bits off and BK sleep; TMR3 stopped; PA0, PA1 low; 1 s; DAC ch1 = 0; flags cleared. No "power hold" output is released: no pin is driven that could cut the supply (C). The radio is switched by a mechanical switch (I); low-battery "shutdown" is a soft off with the MCU still running.

GPS / Bluetooth power gating is outside this report (see the BT/GPS analysis).

### 7.5 Time base and main loop (C, 0x0802D6F0, tick ISR 0x0802915C)

TMR1 (period register 975, prescaler 47) interrupt = the tick (≈1 ms: the ISR counts 1000 ticks per second at 0x080292D2; exact rate depends on the timer clock (I)). The ISR runs keypad scan and the PC4 helper, then decrements ~20 software timers. Main loop slots: 4 ticks (squelch poll, battery-voltage read, misc), 5, 10 ticks (dual watch / power save, VOX), 200, 500, 1000 ticks (battery check, backlight timeout).

---

## 8. Channel fields used by the RF code (RAM copy pointed to by 0x200010E8; layout owned by the CPS report)

| Offset | Bits | Use |
|---|---|---|
| +0 | 7:6 | channel type: 0 DMR, 1 analog (C, 0x0802605E) |
| +1 | 3:0 | scrambler index (0 = off) (C) |
| +2 | 7:6 | power: 1 = table +0x10 (High, I), else table +0x20 (C) |
| +3 | 2:0 | squelch-tail type (C use, values ?) |
| +4 | 3:1 | tone sub-type passed to the tone routine; ≥ 4 → raw code at +26 (C) |
| +4 | 5:4 | modulation 0 FM, 1 AM, 2/3 SSB (C) |
| +4 | 7:6 | bandwidth 0 wide, 1 narrow (I from reg 0x43 values) |
| +5 | u32 LE | RX frequency, 10 Hz units (C) |
| +9 | u32 LE | TX frequency, 10 Hz units (C) |
| +13 | u16 LE bits 11:0 | RX tone value; +14 bits 7:4 = RX tone mode (0 none, 1 CTCSS, 2 DCS, 3 DCS inverted) (C use, I for names) |
| +15 | u16 LE bits 11:0 | TX tone value; +16 bits 7:4 = TX tone mode (C) |
| +26 | u32 LE | raw 24-bit tone code, bit 24 = flag (C) |

---

## 9. Minimum for a first FM transmit/receive

Solid (C): bus pins and framing; the full init list; frequency formula and band table; wide/narrow reg 0x43 and reg 0x40 source; RX-on and TX-on sequences; reg 0x47 AF selector; reg 0x48 volume; reg 0x7D mic gain; BK4819 GPIO bits for RX/TX/APC paths; PF6 band switch; PA bias formula and calibration source/layout; squelch registers and decision timing; CTCSS/DCS registers.

Inferred (I): which reg 0x33 bit is which RT-4D net (behaviour matches exactly); PC6 = speaker mute polarity; PB2 = analog/digital selector; High/Low mapping of the two PA tables; battery scaling; 1 ms tick period.

Unknown (?): exact SCK speed in µs (core clock not determined here); PC4 role; PA0/PC2/TMR3 function; calibration header bytes 12–31 and record bytes +2, +5..+9, +12..+15; meaning of settings byte 0x114 (glitch index).
