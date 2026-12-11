<!-- SPDX-License-Identifier: MIT -->
# RT-6D PRO — platform facts from stock application V2.09

Scope: boot, clocks, power, keys, knob, LEDs, backlight, ADC, DAC, external SPI flash, internal flash, timers/interrupts, display orientation.
Out of scope (other analysts): DMR chip protocol, Bluetooth/GPS, BK4819/RF. Pins seen there are only listed.

Source: application image `upd/fw209.bin` (loaded at 0x08002800). Addresses are code addresses in that image.
Tags: **(C)** confirmed directly from register writes / constants in code; **(I)** inferred from behaviour; **(?)** open. Anything that rests on the RT-4D schematic is a hint only (the RT-4D is a different board): it says what to check on the RT-6D, never what is true there.

All register names below are the reference-manual names of the AT32F423 (CRM, FLASH, PWC, GPIO, TMR, ADC, DAC, DMA, SPI, NVIC, SCB).

---

## 1. Reset, vector table, first microseconds

| Item | Value | Tag / where |
|---|---|---|
| Initial SP (vector 0) | 0x2000BF80 | (C) image offset 0 |
| Reset vector | 0x08002AC1 | (C) |
| Reset handler action | calls the clock-reset routine at 0x08028FD8, then jumps to 0x080029E1 (C-runtime start: copies/decompresses initialised data, zeroes BSS, then calls the application main at 0x0802E304). The HEX start record 0x080029E1 is this runtime entry. | (C) 0x08002AC0 |
| Unused exception/IRQ vectors | point at `b .` loops (0x08002ACA…0x08002ADA). SysTick vector (15) = 0x08002AD9 = a `b .` loop, i.e. SysTick interrupt is never used. | (C) |
| Vector table relocation | the early clock-reset routine writes SCB_VTOR = 0x08000000 (0x08029066); main then writes SCB_VTOR = 0x08002800 (0x0802E30E) before any interrupt is enabled. | (C) |

### 1.1 Early clock reset (runs before C runtime), 0x08028FD8
In order:
1. SCB_CPACR |= 0x00F00000 (FPU full access). (C)
2. CRM_MISC2 (0x400238A4) bits 5:4 = 3 (automatic clock-switch step mode on). (C)
3. CRM_CTRL bit0 (HICK enable) = 1; wait CRM_CTRL bit1 (HICK stable). (C)
4. CRM_CFG bits 1:0 = 0 (system clock = HICK); wait CRM_CFG bits 3:2 = 0. (C)
5. CRM_CTRL &= 0xFEF2FFFF (HEXT, clock-failure detector, PLL, HEXT bypass off). (C)
6. CRM_CFG = 0x40000000; CRM_PLLCFG = 0x00033002; CRM_MISC1 = 0x000F0000; CRM_CLKINT = 0x009F0000 (clear all clock flags). (C)
7. CRM_MISC2 bits 5:4 = 0 (step mode off). SCB_VTOR = 0x08000000. (C)

### 1.2 Main clock configuration, 0x0802907C (first call in main)
1. Same CRM reset as above (0x0802DDE4). (C)
2. FLASH_PSR (0x40023C00) = 0x00000154. (C) Wait-state field = 4 (I).
3. CRM_APB1EN bit28 (PWC clock) = 1; PWC_LDOOV (0x40007010) bits 1:0 = 3. (C)
4. LICK enable (CRM_CTRLSTS, flag bit1 at CRM+0x74); wait stable. (C)
5. HICK enable; wait stable. (C)
6. PLL source = HICK: CRM_MISC1 bit12 set, CRM_PLLCFG: PLLRCS (bit22) = 0, PLL_NS (bits 14:6) = 96, PLL_MS (bits 3:0) = 1, PLL_FR (bits 18:16) = 3 (= divide by 8). (C)
7. PLL enable; wait CRM_CTRL bit25 (PLL stable). (C)
8. CRM_CFG: AHB divider (bits 7:4) = 0 (/1), APB2 divider (bits 15:13) = 0 (/1), APB1 divider (bits 12:10) = 4 (/2). (C)
9. Step mode on, CRM_CFG bits 1:0 = 2 (system clock = PLL), wait bits 3:2 = 2, step mode off. (C)

**No external crystal is used.** HEXT is never enabled (C). PF0/PF1 (HEXT pins) are used as GPIO (PF0 output, PF1 key input) and PC14/PC15 (LEXT pins) as GPIO (C). The board probably has no MCU crystal (I).

**Resulting frequencies.** The vendor clock library computes the PLL output as 8 MHz × NS / (MS × FR) / 2 = 8 × 96 / 8 / 2 = **48 MHz** (C, 0x0802EAD0 and 0x0802DC44: both clock-frequency routines apply the same formula with an 8 MHz HICK-for-PLL constant and a final /2). Every baud rate and delay is computed from that 48 MHz figure, and the 1 kHz system tick (§9) and 440 Hz beep (§6) only come out right at 48 MHz, so 48 MHz is the working value (I, strong). Without the /2 the PLL output would be 96 MHz (?). Either way, copying the same register values and dividers gives stock timing. Verify on hardware with a timed LED blink.

| Clock | Value (at 48 MHz) | Tag |
|---|---|---|
| SYSCLK / HCLK | 48 MHz | (I) |
| APB2 (TMR1, ADC1, USART6) | 48 MHz | (I) |
| APB1 (TMR2/3, SPI2/3, DAC, USART2/3) | 24 MHz; timer kernel clock ×2 = 48 MHz | (I) |
| SysTick | processor clock (SysTick_CTRL bit2 = 1), used only for busy-wait delays: 48 counts/µs | (C) 0x0802DF8C |

### 1.3 main() order (0x0802E304)
clock config → SCB_VTOR = 0x08002800 → SysTick delay setup → delay 200 ms → hardware init (0x080195D8, §1.4) → application init (0x08003678) → endless loop (scheduler at 0x0802D6F0 driven by 1 ms software timers, §9). (C)

### 1.4 Hardware init order (0x080195D8)
1. Peripheral clocks on (0x080238D0): AHB GPIOA/B/C/D/F, DMA1; APB1 DAC, SPI2, SPI3, USART2, USART3, TMR2, TMR3; APB2 ADC1, USART6, TMR1. (C) (UART4 clock is not enabled here.)
2. GPIO (0x08016850), §2 table.
3. DMA1 channel 1 for the ADC (0x08009848), §5.
4. ADC1 (0x08002D64), §5.
5. SPI2 + external flash (0x08015D5C), §7.
6. DAC channel 1 then channel 2 (0x0800833C, 0x08008358), §6.
7. TMR1 1 kHz tick (0x0802912C), TMR3 (0x08029424), §9.
8. USART3 115200, USART6 115200.
9. NVIC (0x08021B66), §9.
10. Display SPI3 + control pins (0x0801D144), §10.
11. **Battery gate:** repeats {delay 200 ms; measure battery} until battery ≥ 6.0 V (value 60, §5). Below 6.0 V the stock firmware never leaves this loop. (C) 0x0801961C–0x08019634
12. PA13, PA14 made outputs, both low (LEDs off) (0x0801D2EC). (C)

The display panel itself is initialised later, from the settings-load path (0x08017376 → 0x0801CF2C). (C)

---

## 2. GPIO map (64-pin AT32F423RCT7)

Mode legend: IN-PU = input with pull-up, OUT = push-pull output, AF = alternate function, AN = analog.

| Pin | Mode at boot | Initial level | Function | Tag / evidence |
|---|---|---|---|---|
| PA0 | OUT | low | set when the receiver opens (0x0800CFA0), cleared at RX end and power-off; audio path control (?) | (C) writes; role (?) |
| PA1 | OUT | low | set/cleared in 0x080104B4 and 0x08017208 (?) | (?) |
| PA2 | IN-PU | – | AFSK data input (edge-timed by TMR3 ISR) | (C) 0x0802953C; owner: data/APRS analyst |
| PA3 | AF7 | – | USART2 RX (NMEA-style frames starting with `$`, i.e. GPS) | (C) |
| PA4 | AN (DAC1) | – | **LCD backlight brightness** (analog level), §4 | (I strong) |
| PA5 | AN (DAC2) | – | **beep / voice-prompt audio**, §6 | (C) |
| PA6 | AN (ADC ch6) | – | **side-key resistor ladder** (side key 1 / side key 2), §3 | (C) thresholds; (I) identities |
| PA7 | AN (ADC ch7) | – | **battery voltage**, §5 | (C) |
| PA8 | IN (no pull) | – | not read with constant arguments (?) | (?) |
| PA11, PA12 | AF8 | – | USART6 (PC programming port; the DMR chip is on USART3) | (C) |
| PA13 (SWDIO) | OUT | low | **green RX LED** | (I) behaviour, §4 |
| PA14 (SWCLK) | OUT | low | **red TX LED** | (I) behaviour, §4 |
| PA15 | AF6 | – | SPI3 hardware CS (display) | (C) |
| PB0 | OUT | high | keypad row R0 (driven low to scan) | (C) |
| PB1 | OUT | low | cleared in 0x0801623C, set in 0x080162CC (RF side) | (?) |
| PB2 | OUT | low | set/cleared in 0x08028E38 (RF side) | (?) |
| PB3 | AF6 | – | SPI3 SCK (display) | (C) |
| PB4 | OUT | high | keypad row R1 | (C) |
| PB5 | AF6 | – | SPI3 MOSI (display) | (C) |
| PB6 | OUT | high | keypad row R2 | (C) |
| PB7, PB8 | OUT (PB8 also read) | low | bit-banged serial bus (clock/data), RF analyst | (C) |
| PB9 | IN-PU | – | **PTT1** (active low) | (C) 0x0802A8D8, 0x080079A8 |
| PB10, PB11 | AF7 | – | USART3 | (C) |
| PB12 | OUT | high | SPI2 CS (external flash), active low | (C) |
| PB13, PB14, PB15 | AF5 | – | SPI2 SCK, MISO, MOSI (external flash) | (C) |
| PC0, PC1 | IN-PU | – | **channel knob encoder A (PC0), B (PC1)**, §3.4 | (C) |
| PC2 | OUT | low | AFSK square-wave output (toggled by TMR3 ISR) | (C) 0x08029518 |
| PC4 | OUT | low | set when a countdown expires (0x0801D3BA) and on some audio events, cleared at 0x080256B0; probably the speaker-amplifier enable | (C) writes; role (I weak) |
| PC5 | switched in/out at run time | – | bidirectional line (RF/DMR side) | (C) |
| PC6 | OUT | low | cleared when RX opens, set at RX end; audio mute (?) | (?) |
| PC7, PC8, PC9 | OUT, switched to input | low | bit-banged serial bus used to read/write 16-bit registers 0x0C, 0x31, 0x71, 0x73 (RF chip; RF analyst) | (C) |
| PC10, PC11, PC12 | IN-PU | – | keypad columns C3, C2, C1 | (C) |
| PC13 | OUT | – | display reset (active low) | (C) |
| PC14 | OUT | – | display D/C (low = command) | (C) |
| PC15 | OUT | high | keypad row R3 | (C) |
| PD2 | IN-PU | – | keypad column C0 | (C) |
| PF0 | OUT | low | never written with a constant afterwards (?) | (?) |
| PF1 | input | – | **Alarm key (orange top button)**, active low | (C) 0x08018F7A; identity (I) |
| PF6 | OUT | low | set/cleared in 0x08004E20, 0x0800A0D8, 0x0802B604 (BT/GPS side) | (?) |
| PF8 | OUT | low | DMR-chip control (pulled low then high in “Update DMR Chip” mode; low at power-off) | (C) writes; role (I) |

GPIO register offsets used: output set 0x18, output clear 0x28, toggle 0x2C, input 0x10. (C)
No EXINT (external interrupt) is used. Every input is polled. (C: no access to EXINT/SCFG.)

---

## 3. Keys

### 3.1 Matrix scan (in the TMR1 1 ms interrupt, 0x08026648 / 0x08026548)
- 4 row outputs, idle high, one driven low at a time: R0 = PB0, R1 = PB4, R2 = PB6, R3 = PC15. (C)
- 4 column inputs with pull-ups, low = pressed: C0 = PD2, C1 = PC12, C2 = PC11, C3 = PC10. (C)
- Each 1 ms tick: read the 4 columns for the row currently low, update 4 bits of a 16-bit map, then move the low level to the next row (order R0→R1→R2→R3→R0). A full matrix refresh takes 4 ms. No settle delay between switching the row and the next read: the read happens one tick later. (C)
- Bit index in the 16-bit map = 4 × row + column. (C)

### 3.2 Key codes (decoder 0x08017F28; only a single bit, or one of two exact patterns, decodes)

| Map value | Row / column | Code | Meaning | Tag |
|---|---|---|---|---|
| 0x0001 | R0/C0 | 1 | digit 1 | (C) code; digit by DTMF table (C, 0x0800734A) |
| 0x0002 | R0/C1 | 4 | digit 4 | (C) |
| 0x0004 | R0/C2 | 7 | digit 7 | (C) |
| 0x0008 | R0/C3 | 14 | `*` | (C) |
| 0x0010 | R1/C0 | 2 | digit 2 | (C) |
| 0x0020 | R1/C1 | 5 | digit 5 | (C) |
| 0x0040 | R1/C2 | 8 | digit 8 | (C) |
| 0x0080 | R1/C3 | 0 | digit 0 | (C) |
| 0x0100 | R2/C0 | 3 | digit 3 | (C) |
| 0x0200 | R2/C1 | 6 | digit 6 | (C) |
| 0x0400 | R2/C2 | 9 | digit 9 | (C) |
| 0x0800 | R2/C3 | 15 | `#` | (C) |
| 0x1000 | R3/C0 | 10 | DTMF “A”; MENU (?) | (C) code; name (?) |
| 0x2000 | R3/C1 | 11 | DTMF “B”; UP or DOWN (the knob also produces 11) | (C) code; name (?) |
| 0x4000 | R3/C2 | 12 | DTMF “C”; DOWN or UP (the knob also produces 12) | (C) code; name (?) |
| 0x8000 | R3/C3 | 13 | DTMF “D”; EXIT/BACK (?) | (C) code; name (?) |
| 0x1111 | C0 low on every row | 20 | key wired from PD2 straight to ground (no row) | (C) pattern; name (?) |
| 0x8888 | C3 low on every row | 21 | key wired from PC10 straight to ground | (C) pattern; name (?) |
| none of the above | – | 24 if PF1 low | Alarm key (orange) | (C) code; name (I) |
| | | 23 if ADC ch6 < 1885 | Side key 2 | (C) threshold; name (I) |
| | | 22 if 1885 ≤ ch6 < 3277 | Side key 1 (acts as PTT2 when “Second PTT” is on) | (C) threshold; name (I) |
| | | 0xFF | no key | (C) |

Front panel: the 16 matrix positions plus codes 20 and 21 give 18 keys, which fits MENU, UP, DOWN, EXIT, A/B, VFO/MR, 0–9, `*` and `#` (I). Codes 20/21 are most likely A/B and VFO/MR. Codes 10–13 follow the usual MENU=A, UP=B, DOWN=C, EXIT=D convention (I, weak). Settle these with a key-test screen on the radio.

Side-key identities (I) come from the settings layout. Short- and long-press function bytes for codes 22, 23, 24 are read at offsets 31/32, 33/34, 35/36 of the 47-byte key-settings block (0x08016A7C). These follow the menu order “Second PTT”(30), “Side Key 1 S/L”, “Side Key 2 S/L”, “Alarm Key S/L”. Offset 30 (“Second PTT”) makes code 22 act as a PTT (0x0802A8E8).

PA6 raw thresholds as voltages with a 3.3 V reference: 1885 ≈ 1.52 V, 3277 ≈ 2.64 V (I).

### 3.3 Debounce and press types (key poll 0x08007988, called about every 1 ms from the scheduler)
- A per-key hold counter runs while the same code is read. When the code changes, the counter is reset. (C)
- **Short press**: reported when the key is released after more than 10 polls (about 10 ms) of a stable code. (C)
- **Long press**: reported while the key is still held, once, after more than 800 polls (about 0.8 s). No short press follows on release. (C)
- While PTT1 (PB9) is held, key events are not reported. Instead, pressing keys 0–15 during transmit starts and stops DTMF tones (0x080079B0–0x080079FE). (C)
- Power-on key checks (0x08003678, code read once): 23 → “Update DMR Chip / Please Wait…” mode; 15 (`#`) → PA13 high, USART6 at 256000 baud for 500 ms; 14 (`*`) → sets a flag; 22 → sets a flag + PA14 high; 20 → remote-kill related screen. (C)

### 3.4 PTT
- PTT1 = PB9, active low, polled every 4 ms (0x0802A8BC). Transmit starts after the PTT state has been stable for 5 polls (about 20 ms). (C)
- PTT2 = side key 1 (code 22) when “Second PTT” is enabled. (C) logic; (I) naming.
- **Earphone-jack PTT: not found in this firmware.** No other input feeds the PTT logic. Most likely the jack PTT is wired in parallel to the PB9 switch (?). On the sister RT-4D it shares the cable-RX line (“RXD/PTT”). On the RT-6D the cable UART is not identified (USART2 is GPS). If that line is a USART RX pin among PB10/PB11/PA11/PA12, it has no ADC channel. The AT32F423 ADC1 inputs are only PA0–PA7 (IN0–7), PB0–PB1 (IN8–9) and PC0–PC5 (IN10–15). Almost every ADC-capable pin has a known stock use: PA0/PA1/PB1/PC2/PC4/PC5 GPIO, PA2 AFSK in, PA3 GPS RX, PA4/PA5 DAC, PA6/PA7 ADC, PB0 key row, PC0/PC1 encoder. The one exception is **PC3**, which the stock firmware never configures and whose connection is unknown. Continuity-test PC3 against the jack PTT contact. If it is not connected there, the jack PTT cannot be read on the ADC (?).

### 3.5 Channel knob (rotary encoder) — polled in the TMR1 1 ms interrupt (0x08007378)
- A = PC0, B = PC1, pull-up inputs. At a detent A = B. (C)
- When not armed: sample A and B. If A ≠ B (one line has moved), store the samples and arm. (C)
- When armed: sample again. If A changed from the stored value, count one step in direction “X” (counter at RAM 0x200011DA) and disarm. Otherwise, if B changed, count one step in direction “Y” (0x200011DB) and disarm. If neither changed, stay armed. (C)
- So one step is counted per detent. The direction is set by which line moves second: A second → X, B second → Y. (C)
- The main loop turns each X step into key code 12 and each Y step into key code 11 (0x0802B8C4 → 0x0801A630). (C) Which way is clockwise: (?).

---

## 4. LEDs, backlight, vibration

| Output | Pin / resource | Behaviour | Tag |
|---|---|---|---|
| Green RX LED | PA13 (SWDIO), active high | on when the receiver opens (0x0800CE90, 0x0800D400); off at RX end (0x080149D0) and when TX starts (0x0800D04E) | (I) behaviour |
| Red TX LED | PA14 (SWCLK), active high | on when TX starts (0x0800D052) and during AFSK data bursts (0x08029B54/0x08029B9E); off at TX end (0x08014994, 0x08015C7E); toggled (blink) in a 4 ms scheduler task (0x08029C54) | (I) behaviour |
| Both LEDs | PA13 + PA14 | both on during flash backup/restore (0x080055CE/0x080055D2, 0x0802510A/0x0802510E) | (C) |
| Top indicator | same bicolour LED (?) | no other LED output found | (?) |
| LCD backlight | **DAC1 → PA4**, 8-bit right-aligned data register (0x40007410) | brightness setting 0..4 → DAC values 0x46, 0x4B, 0x50, 0x55, 0xFF (table at 0x08026838); off = 0x00 | (C) values; (I) that DAC1 drives the backlight |
| Backlight timeout | 1 s scheduler task (0x0802B914) | a seconds counter is compared with the light-timer setting; when reached, DAC1 = 0. Any key/RX event calls the “backlight on” routine (0x08025060), which reloads the brightness value. Setting 0 = always on. | (C) |
| Keypad backlight | no separate output found; probably shares the LCD backlight drive (the RT-4D uses one “BACKLED-EN” net for both) | (?) |
| Vibration | none (no output or UI string) | (?) |

Notes:
- The backlight is not PWM. No timer output channel is configured anywhere (C). Brightness is an analog DAC level into the backlight driver (I).
- PA13/PA14 are the SWD pins. Once the firmware drives them, SWD debugging stops working (C: configured as GPIO outputs at 0x0801D2EC). A test firmware that wants SWD should leave the LEDs alone or delay that init.

---

## 5. ADC

| Item | Value | Tag |
|---|---|---|
| ADC common: clock divider field (bits 19:16 of 0x40012304) | 2 (likely HCLK/4) | (C) value; (?) meaning |
| Internal temperature/VREF | off (bit23 = 0) | (C) |
| Resolution | 12-bit (ADC_CTRL1 bits 25:24 = 0), right aligned | (C) |
| Mode | scan of 2 channels, single shot (no repeat), software trigger | (C) 0x08002D64 |
| Sequence | rank 1 = channel 6 (PA6), rank 2 = channel 7 (PA7); sample-time code 4 for both | (C) |
| Transfer | DMA1 channel 1, ADC1 data register 0x4001204C → RAM 0x200010C4 (2 halfwords), 16-bit both sides, memory increment, circular, priority high; DMA mux enabled (DMA1+0x100 bit0) and channel-1 request = 5 (ADC1) | (C) 0x08009848 |
| Calibration | after enable and ready flag: reset calibration (CTRL2 bit3), wait; start calibration (CTRL2 bit2), wait | (C) |
| Extras | voltage monitor on channel 7 with high threshold 0x100, low 0, interrupt enabled; overflow interrupt enabled. The ISR only counts these events. The vendor uses them as “conversion done” with a 20 ms timeout (0x08016E80). A new firmware can simply poll end-of-conversion. | (C) |
| Rate | conversion started from the 4 ms scheduler slot and from the 1 s battery task | (C) |

**Battery (PA7, channel 7):** battery in units of 0.1 V = raw × 3 / 51 (C, 0x08016EC0). This matches a 300 kΩ / 47 kΩ divider on a 3.3 V reference (RT-4D schematic: 0.0595 V per count vs firmware 0.0588) (I). Pack is 2-cell Li-ion, about 7.4 V nominal (I).
Thresholds (1 s task 0x0802A15C): ≤ 6.0 V → low-battery warning state; ≤ 5.8 V → power-off screen and halt (§8 power); boot waits for ≥ 6.0 V. Battery icon steps in 0x08017032 (C).

**Side keys (PA6, channel 6):** raw value stored unscaled; thresholds in §3.2. (C)

---

## 6. DAC (PA4 = channel 1, PA5 = channel 2)

| Channel | Setup | Use | Tag |
|---|---|---|---|
| DAC1 / PA4 | trigger off, output buffer on, enabled at boot | LCD backlight level (§4); set to 0 at power-off | (C) setup; (I) role |
| DAC2 / PA5 | trigger off, output buffer on; enabled when a tone or prompt starts | audio: (a) **beeps**: TMR2 reloaded so it overflows at 2 × f (prescaler 0, period = 24 000 000 / f − 1 with a 48 MHz timer clock); the TMR2 ISR alternates the 8-bit DAC2 register (0x4000741C) between 0x3F and 0x00, giving an f Hz square wave. Frequencies used: 440, 740, 1628 Hz, among others. (b) **voice prompts / sampled audio**: TMR2 at 8 kHz (prescaler 11, period 499), and the ISR writes one 8-bit sample per tick from a RAM buffer (loaded from external flash) | (C) 0x080058AC, 0x0802935C, 0x08029394 |

The beep path ends at the speaker amplifier. PC4/PA0/PC6 are the probable amp/mute controls (?).

---

## 7. External SPI flash (SPI2)

### 7.1 Bus
| Item | Value | Tag |
|---|---|---|
| Pins | PB13 SCK, PB14 MISO, PB15 MOSI (AF5); CS = PB12 GPIO, active low | (C) |
| SPI2 mode | full duplex, master, MSB first, 8-bit, **CPOL = 1, CPHA = 1 (mode 3)**, software CS, clock divider /2 → 12 MHz from the 24 MHz APB1 | (C) register fields; (I) Hz |
| Byte exchange | write data register, wait RX-not-empty, read; filler byte for reads = 0xA5 | (C) 0x0802E4D0, 0x0802E518 |

### 7.2 Commands used
| Command | Bytes | Use | Tag |
|---|---|---|---|
| 0x90 | 0x90 00 00 00, then read 2 bytes (manufacturer, device) | identification (not 0x9F). The 16-bit result is kept, and its device byte selects the address width. | (C) 0x0802E82C |
| 0x05 | read status 1 | busy poll (bit0) after program/erase | (C) |
| 0x15 | read status 3 | bit0 = current address mode (ADS) | (C) |
| 0x06 | write enable | before program/erase/status write | (C) |
| 0x11 | write status 3 + 1 byte | at boot, sets bit1 (power-up address mode = 4-byte) if the chip was not already in 4-byte mode | (C) 0x08015E50 |
| 0xB7 | enter 4-byte address mode | at boot, after the SR3 write and a 200 ms delay | (C) 0x08015E6E |
| 0x03 | read: 0x03 + address + data | address is **4 bytes when device byte = 0x18 or 0x19**, otherwise 3 bytes | (C) 0x0802E7CC |
| 0x02 | page program: 0x02 + address + 1..256 bytes, then busy poll | same 3/4-byte rule | (C) 0x0802E75C |
| 0x20 | 4 KB sector erase: 0x20 + address (sector × 4096), then busy poll | same rule | (C) 0x0802E8C8 |

Boot sequence (0x08015D5C): CS high → SPI on → ID → if device 0x18 or 0x19 and SR3 bit0 = 0: WREN, write SR3 |= 0x02, delay 200 ms, WREN, 0xB7, delay 200 ms. (C)
Note: the vendor also uses 4-byte addresses for device 0x18 (a 16 MB part). On this radio's 32 MB part (device 0x19) that is correct. (C)
Higher-level write = read 4 KB sector into a RAM buffer (0x20001CA8), erase if any target byte is not 0xFF, merge, program in 256-byte pages. (C) 0x0802E93C

### 7.3 Layout seen from the application (byte addresses in the SPI flash)
| Address | Size | Content | Tag |
|---|---|---|---|
| 0x000000 | 4 KB | primary block, backed up to 0x001000 | (C) copy pairs; content (?) |
| 0x002000 | 1 KB used | **main settings** → RAM 0x2000361C. Validity word at offset 0x0C: 0xABCD = normal; 0x1111/0x2222/0x3333/0x4444 = special states; anything else → reload from backup at 0x003000, then defaults | (C) 0x08017208 |
| 0x003000 | 4 KB | backup of 0x002000 | (C) |
| 0x004000 | 0x2760 bytes | block written from the RAM buffer at app init (0x080039EA); 3 bytes at 0x004000 read elsewhere | (C) |
| 0x01C000 / 0x01D000 | 4 KB each | primary / backup; 0x01C060: **47-byte key-settings block** (second PTT, side-key short/long functions) → RAM 0x20003A1C | (C) |
| 0x01E000 | 0x208 bytes | block → RAM 0x2000A265 | (C) |
| 0x05E000 | – | small record (13 bytes written at factory/reset path) | (C) |
| 0x0C6000 + n × 0x50 | 80-byte records | list records (?) | (C) |
| 0x0D0000 | 12 KB | block (erased/rewritten as 3 sectors) | (C) |
| 0x0D6000, 0x0D7000, 0x0DE000, 0x0E7000 | – | table scans at boot (counts 0x10 / 0x80 / 0x80 / 0x80) (0x08003760–0x08003790) | (C) |
| 0x0D6000 ↔ 0x0EF000 | 4 KB | primary / backup pair | (C) |
| 0x0F0000 ↔ 0x0F1000 | 4 KB | primary / backup pair (48-byte record at 0x0F0000) | (C) |
| 0x0F2000 | 2 + n × 0x30 | count word + 48-byte records | (C) |
| 0x0FE000 ↔ 0x0FF000 | 4 KB | primary / backup: 0x0FE000 (39 bytes → 0x20003C74), 0x0FE400 (0x149 bytes → 0x20003A4B), 0x0FE800 (0xE0 bytes → 0x20003B94) | (C) |
| 0x126000 | 4 KB | block (?) | (C) |
| 0x12E000 | 2 + n × 0xFA | count word + 250-byte records (messages?) | (C) records; (?) meaning |
| **0x19C000** | 96 × 36 bytes | **ASCII font 12 × 24 px**: glyph = (char − 0x20) × 36; 12 columns × 3 bytes (24 bits each) | (C) 0x0800A354 |
| **0x19E000** | 72 bytes per glyph | **GBK 24 × 24 font**: index = (hi − 0x81) × 190 + (lo − 0x40), minus 1 when lo > 0x7F | (C) 0x0800A960 |
| 0x400000 (+4…) | – | table read with 200-byte records (voice prompts / images?) | (C) addresses; (?) |

Calibration and the DMR-chip firmware image were not located with confidence (?). Leave this to the CPS/DMR analyses. “Backing up…” (0x080055C4) copies each primary sector to its backup; the restore routine at 0x08025100 copies back. (C)

---

## 8. Internal flash, power, reset

- **No internal-flash writes.** The application never unlocks the flash controller: no 0x45670123 / 0xCDEF89AB keys, and the only FLASH access is FLASH_PSR. Settings live entirely in the SPI flash. (C)
- The application has no jump into the bootloader. The bootloader update mode is entered by the bootloader itself (key held at power-on), which is not visible in this image. (C: absence) (I)
- **Software reset**: 0x080250D0 shows “Power Off!”, shuts peripherals, then writes SCB_AIRCR = 0x05FA0004 (SYSRESETREQ). Used after factory reset, remote kill, etc. (C)
- **Power hold / power-off**: no power-latch pin exists. “Power off” (0x08028ED0, low battery ≤ 5.8 V) does the following: PA13/PA14 low, clear screen, “Power Off!” at (x 0, y 160), PF8 low, RF/DMR sub-blocks off, TMR3 off, PA0/PA1 low, delay 1 s, DAC1 = 0, clear screen, then the caller loops forever. (C) Real power-off is the mechanical switch in the volume knob (I, from the RT-4D schematic: VR500 pot with switch between BATT and BATT1).
- **Watchdog: none.** No access to WDT (0x40003000) or WWDT (0x40002C00), no reload constants (0xAAAA/0xCCCC). (C: absence) The bootloader could have started the hardware WDT through user option bytes (?). If a test firmware resets every few seconds, check this first.

---

## 9. Timers, SysTick, interrupts

| Timer | Setup | Role | Tag |
|---|---|---|---|
| TMR1 | prescaler 47 (/48), period 975 → 48 MHz/48/976 ≈ 1024.6 Hz; overflow interrupt | **system tick, nominally 1 ms**: ISR (0x0802915C) runs the knob decoder, the keypad row scan, about 20 software countdown timers, and a seconds counter (+1 every 1000 ticks). TMR1 is stopped around bit-banged RF register accesses (0x08025508/0x08025558). | (C) |
| TMR2 | beep: prescaler 0, period 24e6/f − 1; prompts: prescaler 11, period 499 (8 kHz) | DAC2 audio (§6) | (C) |
| TMR3 | prescaler 3, period 454 → 26.37 kHz; interrupt enabled only during data modes | software AFSK modem: TX toggles PC2 with half-periods of 6 or 11 ticks (≈2200 / 1200 Hz) at 22 ticks/bit (≈1200 baud); RX times edges on PA2. (Data analyst.) | (C) |
| SysTick | no interrupt; processor clock; busy-wait delays in 50 ms chunks | delays only | (C) |

**Scheduler** (main loop 0x0802D6F0): software timers reloaded to 1, 4, 5, 10, 200, 500 and 1000 ticks run task groups. Key poll every 1 tick; PTT poll and ADC start every 4; battery and backlight timeout every 1000. (C)

**NVIC** (0x08021B66): priority grouping 3 (4 preemption bits, 0 sub-priority bits; SCB_AIRCR written with key 0x05FA). (C)

| IRQ | Peripheral | Preemption | Tag |
|---|---|---|---|
| 39 | USART3 | 0 | (C) |
| 18 | ADC1 | 0 | (C) |
| 11 | DMA1 channel 1 | 0 | (C) |
| 71 | USART6 | 0 | (C) |
| 38 | USART2 | 1 | (C) |
| 25 | TMR1 overflow | 1 | (C) |
| 28 | TMR2 | 0 | (C) |
| 29 | TMR3 | 0 | (C) |
| 52 | UART4 | vector present (0x0802D079); NVIC enable not found in the init | (?) |

Stored priority byte = preemption × 16. (C)

---

## 10. Display: bus, init, orientation

### 10.1 Bus
SPI3: transmit-only half duplex, master, MSB first, 8-bit, **CPOL = 1, CPHA = 0 (mode 2)**, divider /2 (≈12 MHz), hardware CS output on PA15 (CTRL2 bit2). PB3 = SCK, PB5 = MOSI, PC14 = D/C (low = command), PC13 = reset. Each byte waits for transmit-buffer-empty only. (C) 0x0801D144, 0x0801D278–0x0801D2DA

### 10.2 Init sequence (0x0801CF2C), bytes as sent (cmd = D/C low)
Reset: PC13 high, 1 ms, low, 1 ms, high, 120 ms. Then:
`FE`, `FE`, `EF`, `B3 03`, `B6 01`, `A3 11`, `21` (inversion on), `36 E0`, `3A 05` (16-bit RGB565), `B4 21`, `B1 C0`, `E6 50 43`, `E7 38 43`,
`F0 0C 46 25 56 AC 24 25 00 00 12 15 16 17 0F`,
`F1 00 26 25 3A B9 0F 10 00 00 07 07 17 16 0F`,
`35 00` (tearing effect on), `44 00`, `FE`, `FF`, `11` (sleep out), 120 ms, `29` (display on), `2A 00 00 01 3F`, `2B 00 00 00 EF`, `2C`, then 76 800 pixels of the background colour. (C)

**Colour:** every pixel word is sent as the bitwise NOT of the intended RGB565 value (0x0801CEE4, 0x0801CF1A, 0x0800A3C8). Together with command 0x21 (inversion on), this gives the stock look. To reproduce it, send INVON and inverted words (or neither). (C)

### 10.3 Orientation
- The window routine (0x0801D23C) takes logical (x0, x1, y0, y1). It sends **x0..x1 with RASET (0x2B)** and **y0..y1 with CASET (0x2A)**, then RAMWR. (C)
- Full-screen clears use x = 0..239, y = 0..319 (0x08028EEA, 0x080037C2), so **the UI is drawn in a 240-wide × 320-tall portrait coordinate system**. (C)
- MADCTL 0xE0 (MY = MX = MV = 1) makes the controller's CASET span 320 and RASET span 240, which matches the end-of-init window (CASET 0..319, RASET 0..239). (C) The firmware then maps logical x to the 240 axis and logical y to the 320 axis. Net effect: a portrait UI on a controller left in its exchanged (MV) addressing. (I)
- Text runs left to right with a 12 px advance in x. A new line is **y − 28**, and after the last line it wraps to y = 292 (0x0800B084–0x0800B096). So **y grows upward and the origin is the bottom-left of the portrait screen**: first line at y = 292 (top), title lines at y = 212 then 180 below it, “Power Off!” at y = 160. (C) code; (I) screen direction
- Pixel stream order inside a window: all y values of one x column first (y ascending), then the next x. Glyphs are stored as 12 columns × 24 bits, first bit = lowest y. (C) 0x0800A394–0x0800A3F4
- A menu scrollbar is drawn at x = 226..231, y = 100..197 (0x0801CE5C), i.e. a vertical bar near the right edge. This fits the portrait reading. (C) coordinates; (I) meaning
- Hardware check: draw a small rectangle at logical (0..20, 0..20). It should appear at the bottom-left of the upright screen. If it appears mirrored, MX or MY differs from this reading.

---

## 11. Other pins noted for other analysts (not investigated)
USART2 RX PA3 = GPS NMEA (C). USART3 PB10/PB11 at 115200 = DMR chip HF6853 (C, HF6853 analysis). USART6 PA11/PA12 = PC programming port, 115200 normally, 256000 in a boot mode (C). UART4 pins not found. Bit-banged buses: PB7/PB8 and PC7/PC8/PC9 (RF chip registers 0x0C, 0x31, 0x71, 0x73 via the PC bus). Bit 1 of register 0x0C is used as “carrier present” (C). PF8 is used in “Update DMR Chip” mode. AFSK modem on PA2/PC2 with TMR3.

## 12. Working scripts
`re/platform-work/`: `dis.py` (address-range disassembly), `tr.py` (per-function call/peripheral-store trace), `lit.py` (literal-pool cross references), `pins.py` (GPIO set/clear sites per pin).
