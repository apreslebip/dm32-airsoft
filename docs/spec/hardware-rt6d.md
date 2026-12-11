<!-- SPDX-License-Identifier: MIT -->
# Radtel RT-6D PRO hardware

A DMR and FM handheld on an Artery AT32F423 MCU, a Beken BK4819 transceiver and a Horketech HF6853 DMR baseband chip,
with a 2.4" 240 x 320 color display, GPS and a Bluetooth audio module (?). The iRadio R6000 is sold as the same radio (?).
The Radtel RT-4D and the iRadio DM-UV4R use the same three chips on a different board (48-pin MCU, 1.44" mono display,
no GPS): whether their RF, DMR and audio circuits match the RT-6D's is (?). No RT-6D has run RadioFoundry yet: nothing here is measured on a radio unless marked `(measured)`.

Facts come from the stock application V2.09 (extracted from the vendor update tool), the vendor programming software
V2.04, the published RT-4D schematic (Radtel drawing RT4DDLT01 V2.1, 2024-06-04, published by OpenRTX as
`Schematics/RT4D-Schematic.pdf` in OpenRTX-external-docs), an owner's teardown of an RT-6D Pro
(RadioFoundry issue #562) and the Viva-Telecom reviews of the RT-4D and RT-6D. `(C)` confirmed in the stock code,
`(I)` inferred from the RT-6D's own code or teardown, `(?)` not determined, `(RT-4D)` known only from the sister
RT-4D (its schematic, photos or measurements): a hint of what to check on the RT-6D, never a fact about it.

Detailed specs:

- [hardware-rt6d-platform.md](hardware-rt6d-platform.md): clocks, boot, GPIO map, keys, LEDs, ADC, DAC, external flash, timers, display.
- [hardware-rt6d-rf.md](hardware-rt6d-rf.md): BK4819 bus, init, frequency, TX/RX sequences, power, calibration, squelch, tones, dual watch, power save, battery.
- [hardware-rt6d-hf6853.md](hardware-rt6d-hf6853.md): the HF6853 serial protocol, power-up, channel set-up, PTT, calls, SMS, remote commands.
- [hardware-rt6d-bt-gps.md](hardware-rt6d-bt-gps.md): GPS input and the Bluetooth module protocol.
- [hardware-rt6d-cps.md](hardware-rt6d-cps.md): the vendor CPS serial protocol and memory map (for backups).

## 1. Chips

| Part | Marking | Role | Source |
| --- | --- | --- | --- |
| MCU | Artery AT32F423RCT7 (64-pin, 256 KB flash, 48 KB SRAM) | everything | owner teardown; flash end and stack top match (C) |
| RF transceiver | Beken BK4819 | FM / AM / SSB receive, FM transmit; driven by the MCU in analog mode and by the HF6853 in DMR mode | owner teardown (C) |
| DMR baseband | Horketech HF6853 | DMR framing and vocoder, own firmware (seen version 01.02.00.13 on an R6000) | owner teardown (C) |
| SPI NOR | 25Q256 (32 MB) on the RT-6D Pro; 25Q128 (16 MB) on an R6000; PUYA on the RT-4D | settings, channels, contacts, fonts, calibration | owner teardown, user reports |
| Display | 2.4" IPS, 240 x 320, Galaxycore GC9xxx-class controller (unlock FE/EF), SPI | | stock init (C), Radtel spec |
| GPS | ATGM336H | NMEA on USART2 | owner teardown, stock code (C) |
| Bluetooth | unidentified; the stock driver speaks the binary UART control protocol of Beken BK3254/BK3266-class audio modules | headset audio | stock code (I) |
| FM broadcast receiver | part (?); BK1080 on the RT-4D (RT-4D) | bit-banged two-wire bus on PB7/PB8, tuned 76-108 MHz (C) | stock code |
| RF power transistors | (?); H0606E 7 W FETs on the RT-4D (RT-4D) | | Viva-Telecom RT-4D review |
| Clock | no MCU crystal: PLL from the internal 48 MHz oscillator (C); BK4819 reference (?), 26 MHz TCXO on the RT-4D (RT-4D) | | stock code |

## 2. Flash layout and update

- Internal flash: 0x08000000-0x080027FF is the vendor bootloader (10 KB, read-protected). The application is linked at
  0x08002800 and may use up to 0x0803FFFF (246 KB). The stock application ends at 0x080398D3 and never writes internal
  flash (C). Its reset handler sets VTOR to 0x08002800 before enabling interrupts (C).
- Update protocol (vendor update tool, PC side, 115200 8N1): connect `39 33 05 10 D3` (repeated until ACK), start
  `39 33 05 55 18`, then 246 frames of 1028 bytes: `57` ('W'), offset/256 (low byte), `00`, 1024 data bytes, checksum
  = (sum of the 1027 preceding bytes + 0x52) mod 256; end `39 33 05 EE B1`. The radio answers `06` (ACK) or `FF`
  (error). The image is plain (no encryption). Update mode: hold PTT while switching on (C, update tool).
- Exchange order (C, update tool): the PC sends connect frame 1; the first `06` makes it send connect frame 2, the
  second `06` connect frame 3, and the third `06` the start frame (three connect frames and three `06` in all); from then on each `06`
  makes it send the next data frame, with a 50 ms pause after each write. It stops after the 246th frame without
  waiting for a last `06` and never sends the end frame. `FF` is an error; `00` and `32` are ignored.
- Image: 251,904 bytes (0x3D800) starting at 0x08002800. Bytes the image does not cover are sent as `00`, not `FF` (C).
  The second byte of a data frame is (offset / 256) mod 256, so it repeats every 64 KB; the third byte is always 0.
- The vendor update tool (a .NET program, `Radtel_6D_Update V2.09`) carries the stock application as Intel HEX text, in
  UTF-16LE in its user-string heap, starting with the record `:020000040800F2` (extended linear address 0x0800) and
  ending with an end-of-file record (C). A stock restore can take that file directly.
- A stock image can be put back with the same protocol, so flashing is reversible as long as the bootloader is intact.

## 3. Serial ports

| Port | Pins | Speed | Use |
| --- | --- | --- | --- |
| USART2 | PA3 RX only (AF7) | 4800-256000, user setting, default 9600 | GPS NMEA in (C). GPS power: PA1 high (C) |
| USART3 | PB10 TX / PB11 RX (AF7) | 115200 | HF6853 DMR chip (C) |
| USART6 | PA11 / PA12 (AF8) | 115200; 256000 in a boot mode | PC programming port (CPS frames `34 52 …`) and DMR-chip firmware passthrough (C) |
| UART4 | (?) | (?) | Bluetooth module. The stock application never clocks, maps or enables it (C): Bluetooth may not work on V2.09, or the bootloader sets it up (?) |

Whether the PC port reaches the USB-C connector through a USB-serial bridge or the earphone jack is (?).

## 4. GPIO map (consolidated)

| Pin | Role | |
| --- | --- | --- |
| PA0 | set when the receiver opens, cleared at RX end (audio path ?) | (?) |
| PA1 | GPS power enable, high = on | (C) |
| PA2 | AFSK 1200 data input, edge-timed by TMR3 | (C) |
| PA3 | USART2 RX, GPS | (C) |
| PA4 | DAC1: LCD backlight level (0x46/0x4B/0x50/0x55/0xFF, 0 = off) | (I strong) |
| PA5 | DAC2: beeps (TMR2) and 8 kHz voice prompts | (C) |
| PA6 | ADC ch6: side-key resistor ladder (thresholds 1885 / 3277) | (C) |
| PA7 | ADC ch7: battery, 0.1 V units = raw x 3 / 51 (C); the RT-4D has a 300k/47k divider (RT-4D) | (C) |
| PA8 | input, unused (?) | (?) |
| PA11, PA12 | USART6, PC port | (C) |
| PA13 (SWDIO) | green RX LED | (I) |
| PA14 (SWCLK) | red TX LED | (I) |
| PA15, PB3, PB5 | SPI3 CS, SCK, MOSI: display | (C) |
| PB0, PB4, PB6, PC15 | keypad rows | (C) |
| PD2, PC12, PC11, PC10 | keypad columns (pull-up) | (C) |
| PB1 | RF side (?) | (?) |
| PB2 | analog / digital audio selector, high in DMR | (I); named DIG/ANA-SW on the RT-4D (RT-4D) |
| PB7, PB8 | bit-banged two-wire bus, FM broadcast receiver | (I) |
| PB9 | PTT1, active low | (C) |
| PB10, PB11 | USART3, HF6853 | (C) |
| PB12 | SPI2 CS (external flash) | (C) |
| PB13, PB14, PB15 | SPI2 SCK, MISO, MOSI | (C) |
| PC0, PC1 | channel knob encoder A, B | (C) |
| PC2 | AFSK square-wave output (TMR3) | (C) |
| PC4 | speaker amplifier enable (?) | (I weak) |
| PC5 | bidirectional line; pulled low while a Bluetooth link is up | (?) |
| PC6 | audio mute, high = muted | (I) |
| PC7, PC8, PC9 | BK4819 SCK, SCN, SDA (SDA bidirectional) | (C) |
| PC13, PC14 | display reset, display D/C | (C) |
| PF0 | (?) | (?) |
| PF1 | orange top (alarm) key, active low | (C) |
| PF6 | TX band select, low = UHF | (I) |
| PF8 | HF6853 power enable | (C) |

Key codes, the side-key ladder, the second-PTT option and debounce times are in the platform spec. The earphone-jack
PTT is not found in the stock code; PC3 is the only ADC-capable pin the stock firmware never configures (?).

PA13 and PA14 are the SWD pins: once the application drives the LEDs, SWD debugging is lost. A test firmware should
leave them as SWD until the board is known.

## 5. Boot and power

- No external crystal: the PLL runs from the internal 48 MHz oscillator. The stock clock code points to a 48 MHz system
  clock (APB1 24 MHz, APB2 48 MHz); 96 MHz is not excluded (?). A timed LED blink settles it.
- No power-hold pin (C). The radio is probably switched by the volume knob's switch: true on the RT-4D (RT-4D), (?) here. The stock "Power Off!"
  screen at 5.8 V only shuts peripherals down.
- The stock firmware waits at boot until the battery reads at least 6.0 V: a bench supply must give at least that (C).
- The MCU never sleeps (no WFI/WFE in the image). In analog mode the BK4819 sleeps N x 200 ms and listens 200 ms (C).
- No watchdog is set by the application (C); whether the bootloader starts one through option bytes is (?).

## 6. Display

SPI3 mode 2, hardware CS on PA15, D/C on PC14, reset on PC13 (high 120 ms after release). The init sequence, byte by
byte, is in the platform spec section 10. MADCTL 0x36 = 0xE0: the UI coordinate system is 240 x 320 portrait, logical
x on the row command 0x2B, logical y on the column command 0x2A, origin bottom-left (I, from the drawing code).
Color: display inversion is on (0x21) and the stock firmware writes every pixel inverted (C).

## 7. Calibration

Per-radio calibration is in the external flash at 0x000000, with a backup copy at 0x001000, marked by the byte 0x9A.
When neither copy is valid, the stock firmware falls back to defaults stored in its own image at 0x08030E24 (C). Each
band record is 0x70 bytes at 0x20 + band x 0x70: frequency offset, deviation, 16-entry tables for high and low PA bias
(per 5 MHz) and noise / RSSI squelch thresholds (wide, narrow). See the RF spec section on calibration.

The vendor CPS never reads these blocks. A backup before the first flash must read external flash 0x000000-0x001FFF
at least; whether the stock firmware answers CPS read requests for blocks 0-7 is (?). If it does not, a small read-only
firmware must dump the flash before anything else is written.

## 8. RF facts that limit transmission

Viva-Telecom (RT-6D, 2026): second harmonic at 145 MHz is -67 dBc; at 27 MHz it is 18 dB above the carrier and at
300.2 MHz only 4.6 dB below it. Transmission must stay inside the vendor's TX ranges (136-174 MHz and 400-470 MHz),
where the low-pass filters work.

## 9. Measured elsewhere

- RT-4D, a different board with the same chips (RT-4D): about 1 A in high-power transmit, 36 mA standby in analog mode (stock power
  save not working), 35 mA standby in DMR mode, DMR sensitivity -121 dBm at 434 MHz (Viva-Telecom).
- RT-6D battery: 2375 mAh measured; USB charging at about 7 W, about 3 h for a full charge (Viva-Telecom).

## 10. Open points for the first radio

1. Read external flash 0x000000-0x001FFF (calibration) and blocks 0-15 over the CPS protocol, read-only.
2. System clock (48 or 96 MHz), bootloader watchdog.
3. Display orientation and color inversion: draw a box at logical (0..20, 0..20).
4. Key-code identities (MENU, arrows, back, A/B, VFO/MR, side keys), knob direction.
5. Earphone-jack PTT pin (continuity test against PC3 and others) and the second jack contact a two-button PTT cable grounds.
6. Bluetooth module: is it fitted, which part, which UART pins.
7. Roles of PA0, PB1, PC4, PC5, PC6, PF0, PF6.
8. USB-C data or charge only.
