# ftdude

*An avrdude-style command-line flasher for FTDI and LGT programmers.*

![C11](https://img.shields.io/badge/C-11-00599C?logo=c&logoColor=white)
![CMake](https://img.shields.io/badge/CMake-3.15+-064F8C?logo=cmake&logoColor=white)
![Platform](https://img.shields.io/badge/platform-Windows%20|%20Linux%20|%20macOS-4c4c4c)
![Version](https://img.shields.io/badge/version-1.8.0--alpha.10-orange)
![Licence](https://img.shields.io/badge/licence-MIT-blue)

[About](#about-the-project) · [Getting Started](#getting-started) · [Usage](#usage) · [Deutsch](LIESMICH.md)

## Table of contents

- [About the project](#about-the-project) — [Built with](#built-with) · [Features](#features)
- [Getting started](#getting-started) — [Prerequisites](#prerequisites) · [Build](#build)
- [Usage](#usage) — [Programmers](#programmers--c) · [Wiring](#wiring) · [Examples](#examples) · [Verbosity](#verbosity-and-tracing)
- [avrdude compatibility](#avrdude-compatibility)
- [Known limitations](#known-limitations)
- [Testing](#testing)
- [Roadmap](#roadmap)
- [Contributing](#contributing)
- [Licence](#licence)
- [Acknowledgments](#acknowledgments)

## About the project

ftdude is a single, self-contained command-line tool that flashes AVR microcontrollers through **FTDI** USB interface chips (and the register-compatible **LGT8F328P**), speaking a subset of the familiar **avrdude** CLI. It rolls what used to be several separate FTDI flash tools into one binary: `-c` picks the programmer and transport, `-p` the part, and `-U flash:…` / `-U eeprom:…` the operation.

Unlike avrdude, ftdude needs **no `avrdude.conf`** and no external configuration — the part catalogue and fuse tables are built in. It deliberately covers **FTDI and LGT** over **SPI-ISP and LGT-SWD only**; it is not a full avrdude replacement (see [avrdude compatibility](#avrdude-compatibility)).

### Built with

- **C11** — no runtime dependencies beyond the FTDI drivers
- **CMake** (>= 3.15) — Windows (MSVC), Linux, Raspberry Pi (aarch64)
- **FTDI D2XX** (`ftd2xx`) and **LibFT4222** — vendor SDKs, placed alongside the sources

### Features

- Flash **write / read / verify** in Intel-HEX **and** raw binary
- **EEPROM** write / read / verify, with read-diff (only changed bytes are written)
- **Fuse** read plus **model-specific decode** for ~199 AVR types; set fuse bits **by name** (`--fuses-set EESAVE=0`)
- Signature read, chip erase, dry-run (`-n`), quiet (`-q`), configurable ISP clock (`-B`)
- Multiple `-U` operations per invocation; clean stdout/stderr separation, avrdude-style
- **Auto-detect**: with exactly one FTDI attached, `-c` may be omitted
- Six transports: MPSSE-SPI, FT232R sync-bitbang and FT4222 hardware SPI (AVR-ISP); LGT-SWD over each of those

## Getting started

### Prerequisites

- An FTDI-based interface: an **FT232H cable (e.g. C232HD)**, an FT2232H / FT4232H(A), an HP-series chip (FT2x3xHP / FT4x3xHP), an FT2232D, an FT232R(N) / FT245R(N) / UM232R, or a UMFT4222EV board.
- The FTDI **D2XX** driver and the **LibFT4222** SDK.
- A C toolchain and **CMake >= 3.15**.

Place the vendor SDKs next to the sources (as in the `ft4222` reference layout):

```
ft4222/libft4222.h   + ft4222/windows/dll/{amd64,x86}/...
ftd2xx/ftd2xx.h      + ftd2xx/win/{AMD64,x86}/...
```

On Linux / Raspberry Pi, install D2XX and LibFT4222 (headers to `/usr/local/include`, libraries to `/usr/local/lib`).

### Build

```
cmake -S . -B build -A x64          # Windows (MSVC)
cmake --build build --config Debug
```

```
cmake -S . -B build                 # Linux / Raspberry Pi
cmake --build build
```

The executable lands in `build/Debug/ftdude.exe` (Windows) or `build/ftdude` (Linux). If your FTDI SDK lives elsewhere on Linux, pass `-DFT4222_ROOT=/path`.

## Usage

```
ftdude [-c <prog>] -p <part> [--sck <kHz>] [-F] -U <mem>:<op>:<file>[:<fmt>]
```

`-p` selects the part (or `-p ?` to list all ~199; omit it to auto-detect by signature). `<mem>` is `flash | eeprom | lfuse | hfuse | efuse | lock | signature`, `<op>` is `w | r | v`, and `<fmt>` is `i` (Intel-HEX, default), `r` (raw binary), `h/d/b/o` (fuse/signature values) or `m` (immediate).

Convenience flags: `--flash` / `--verify` (auto-detect input), `--dump` (Intel-HEX output), `--flash-bin` / `--dump-bin` (raw binary), `--flash-srec` / `--dump-srec` (Motorola S-record), `--flash-elf` (ELF, read-only), `--eeprom` / `--eeprom-verify` / `--eeprom-dump`, `--fuses`, `--fuses-set NAME=0|1 …`, `--id`, `--erase`. Plus `-D` (no auto-erase), `-n` (dry-run), `-q` (quiet), `-B <clock>`. `--json` streams machine-readable NDJSON results on stdout (for scripts/GUIs); the human log stays on stderr.

### Programmers (`-c`)

| `-c` | Transport |
|------|-----------|
| `mpsse` / `c232hd` / `ft2232` / `ft4232` / `ft2232d` | AVR-ISP via MPSSE-SPI (FT232H / FT2232H / FT4232H(A) / HP series / FT2232D) |
| `bitbang` / `um232r` / `ft232r` / `ft245r` | AVR-ISP via sync-bitbang (FT232R/RN, FT245R/RN, UM232R) |
| `ft4222` | AVR-ISP via FT4222 hardware SPI |
| `lgt` / `c232hd_lgt` | LGT8F328P via SWD (MPSSE-GPIO) |
| `lgtfast` | LGT8F328P via SWD, MPSSE shift-reads (fast verify; **different wiring**) |
| `lgt232r` | LGT8F328P via SWD on FT232R sync-bitbang |
| `lgt4222` | LGT8F328P via SWD on FT4222 GPIO (novelty; very slow) |

### Wiring

**C232HD cable to AVR ICSP (3.3 V):**

| C232HD wire | Signal | ICSP pin |
|-------------|--------|----------|
| orange | SCK | 3 |
| yellow | MOSI | 4 |
| green | MISO | 1 |
| brown | RESET | 5 |
| red | VCC | 2 |
| black | GND | 6 |

The standard C232HD-DDHSP-0 red wire is 5 V VBUS; power 3.3 V-only targets externally.

**Full C232HD wire ↔ ADBUS reference** (pad numbers and colours per FTDI datasheet FT_000430). The UART names are how the datasheet labels the pads; the pins are plain ADBUS lines in MPSSE mode. The I/O pins are 3.3 V cells, 5 V-tolerant.

| Pad | Colour | UART name | ADBUS | `mpsse` ISP | `lgt` | `lgtfast` |
|---|---|---|---|---|---|---|
| 1 | red | VCC | — | VCC | VCC | VCC |
| 2 | orange | TXD | AD0 | SCK | SWC | SWC |
| 3 | yellow | RXD | AD1 | MOSI | SWD | SWD (bridged) |
| 4 | green | RTS# | AD2 | MISO | RSTN | SWD (bridged) |
| 5 | brown | CTS# | AD3 | RESET | free | RSTN |
| 6 | grey | DTR# | AD4 | free | free | free |
| 7 | purple | DSR# | AD5 | free | free | free |
| 8 | white | DCD# | AD6 | free | free | free |
| 9 | blue | RI# | AD7 | free | free | free |
| 10 | black | GND | — | GND | GND | GND |

Grey (DTR# / **AD4**) is unused by every transport — the natural pin for a status LED (below).

#### Status LED (optional, experimental)

The stock C232HD has red/green LEDs in the connector hood, but they are wired to the FT232H's TXLED#/RXLED# outputs, which are **UART-mode activity signals**: they do not pulse on MPSSE (SPI/SWD) traffic, and they are not on the flying leads, so they cannot indicate flashing.

For a driveable status light, wire an LED (+ ~330 Ω to GND) to a spare ADBUS lead — **grey (DTR# / AD4)** is free on every transport. Because AD4 rides in the same MPSSE *Set Data Bits Low Byte* word as SCK/MOSI/SWD, it can be toggled per phase (e.g. blink on erase, solid on write, solid on verify-OK, fast blink on error) with exact timing and no EEPROM changes. Output drive strength is EEPROM-selectable (4/8/12/16 mA, default 4 mA) via FT_PROG.

Plug-and-play alternative without soldering: use an **FT232H / FT2232H breakout board** instead of the cable. There the ACBUS pins (C0–C7) are broken out on headers and driveable in software (FT232H high byte via *Set Data Bits High Byte*, or the free second channel on an FT2232H), so an LED — or an existing on-board user LED — drops straight onto a header pin.

*(`--led <pin>` covers **all transports** since 1.8.0-alpha.7: `4-7` / `ad4-ad7` = MPSSE ADBUS (low byte), `ac0-ac7` = MPSSE ACBUS via *Set Data Bits High Byte* (H-series; FT2232D only AC0–3; rejected on FT4232H — no high byte), `d4-d7` = FT232R sync-bitbang, `g0-g3` = FT4222 GPIO (`ft4222`: g0–g2, GPIO3 is RESET; `lgt4222`: g3 only), and — **experimental** since 1.8.0-alpha.9 — `c0-c3` = FT232R CBUS bit-bang for the on-board LEDs of common adapter boards (see below). Invalid pin/transport pairings fail at open with a clear message. The default build stays byte-identical when `--led` is absent.)*

**Per-interface status-LED options.** The stock TX/RX LEDs are UART-only on every device, but each interface exposes free, software-driveable pins:

| Interface (chip) | Transports | Free driveable pins | Driven via |
|---|---|---|---|
| FT232H (C232HD, breakout) | `mpsse` `lgt` `lgtfast` | AD4–AD7, plus all ACBUS AC0–AC7 | Set Data Bits Low / High Byte |
| FT2232H (mini-module, breakout) | `mpsse`/`ft2232` `lgt` `lgtfast` | AD4–7, AC0–7, **and the entire second channel** | low/high byte; channel B separate |
| FT4232H / FT4232HA | `mpsse`/`ft4232` `lgt` `lgtfast` | AD4–7 of the active channel (no high byte), + 3 other channels | low byte; other channels separate |
| FT2232D | `mpsse`/`ft2232d` (ISP only) | AD4–7, AC0–3 (12-bit port), + channel B | low byte + 4-bit high byte |
| FT232R/RN, FT245R/RN, UM232R | `bitbang` `lgt232r` | D4–D7 (in the sync-bitbang byte); CBUS0–3 (experimental) | direction mask + output byte; CBUS bit-bang (0x20) |
| FT4222H (UMFT4222EV) | `ft4222` `lgt4222` | `ft4222`: g0–g2 (GPIO3 = RESET) · `lgt4222`: g3 | FT4222 GPIO API (not MPSSE) |
| HP series (232HP/233HP/2232HP/4232HP) | as their non-HP twins | as above per type | as above |

The H-series expose ACBUS via *Set Data Bits High Byte* (0x82); **FT4232H has no per-channel high byte** (low byte only). The **FT2232H is the most convenient** — ftdude drives only channel A, so channel B's 16 pins are entirely free for an independent LED. **FT4222H** is the odd one out: no MPSSE, so a LED there runs through the FT4222 GPIO API on its own code path.

**Phase patterns** (since 1.8.0-alpha.8): during flash/EEPROM operations the LED signals the phase via the flash layer's `set_led` hook — solid on while erasing, one toggle per page while writing, half rate while verifying, quarter rate while reading. A successful run ends with the LED dark; a verify error latches it on until the run ends. Outside these operations (e.g. `--id`) the plain activity heartbeat of alpha.1 remains, decimated on buses where a toggle costs its own command (ACBUS 1/8, FT4222 GPIO 1/32). Erase, write and verify are thus distinguishable at a glance on the bench.

**CBUS (experimental, 1.8.0-alpha.9):** `--led c0-c3` drives the FT232R CBUS pins via CBUS bit-bang (`FT_SetBitMode` mode 0x20) — on most adapter boards CBUS0/CBUS1 are the on-board TX/RX LEDs. Prerequisite: reprogram the pin from its factory function (TXLED#/RXLED#) to **I/O MODE** in FT_Prog (back up the EEPROM before writing). Each state change costs its own USB command, so the idle heartbeat is decimated to 1/1024; the phase patterns (one event per page) carry the display. FTDI documents CBUS bit-bang as concurrent with the **UART** only — coexistence with **sync bit-bang** is unspecified. The failure mode is loud, not silent: if the main mode drops, programming enter/verify fails at the first LED switch. Plan B in that case: re-assert sync bit-bang after every CBUS write. Test on a sacrificial chip first.

#### Other transports

- **`bitbang` — FT232R / UM232R to AVR ICSP:** TXD(D0)=SCK->3, RXD(D1)=MOSI->4, RTS#(D2)=MISO->1, CTS#(D3)=RESET->5, VIO->2 (VCC), GND->6. FT232R bitbang caps at roughly 0.5-1 MHz SCK.
- **`ft4222` — UMFT4222EV (Mode 0) to AVR ICSP, 3.3 V:** JP5.9=SCK->3, JP5.7=MOSI->4, JP5.8=MISO->1, JP4.7=GPIO3=RESET->5, JP5.2=VOUT3V3->2 (VCC), JP4.3=GND->6. Set jumper JP8 1-2 for 3.3 V I/O.
- **`lgt` — C232HD to LGT8F328P (SWD):** orange=SWC, yellow=SWD (bidirectional), green=RSTN, red=VCC, black=GND.
- **`lgtfast` — C232HD to LGT8F328P (SWD), fast verify:** orange=SWC, **yellow _and_ green both to SWD** (bridged, no resistor), brown=RSTN, red=VCC, black=GND. The MPSSE shift-in samples ADBUS2, so SWD must reach ADBUS1 (drive) *and* ADBUS2 (sense); RESET therefore moves to ADBUS3.

#### Bare-chip pinouts

The role assignment never changes: MPSSE uses xDBUS0=SCK, xDBUS1=MOSI, xDBUS2=MISO, xDBUS3=RESET; sync-bitbang uses D0=SCK, D1=MOSI, D2=MISO, D3=RESET. Physical IC pins per package:

| Chip (package) | SCK | MOSI | MISO | RESET |
|---|---|---|---|---|
| FT232H (48 LQFP/QFN) | 13 | 14 | 15 | 16 |
| FT2232H (64) — channel A / B | 16 / 38 | 17 / 39 | 18 / 40 | 19 / 41 |
| FT4232H·HA (64) — A / B | 16 / 26 | 17 / 27 | 18 / 28 | 19 / 29 |
| FT4232H-56Q — A / B | 12 / 22 | 13 / 23 | 14 / 24 | 15 / 25 |
| FT2232D (48 LQFP) — channel A | **24** | **23** | **22** | **21** |
| FT233HP (64 LQFP/QFN) | 28 | 29 | 30 | 31 |
| FT232HP (56 QFN) | 23 | 24 | 25 | 26 |

| Chip (SSOP-28) | SCK (D0) | MOSI (D1) | MISO (D2) | RESET (D3) |
|---|---|---|---|---|
| FT232R / FT232RN | TXD = 1 | RXD = 5 | RTS# = 3 | CTS# = 11 |
| FT245R / FT245RN | D0 = 1 | D1 = 5 | D2 = 3 | D3 = 11 |

> **FT2232D caveat:** its ADBUS pin order runs *backwards* (24→21) compared to the FT2232H (16→19). Wiring from H-series muscle memory swaps SCK and RESET. (FT232RN in QFN-32: TXD=30, RXD=2, RTS#=32, CTS#=8.)

**FT4222H (QFN-32, chip mode 0)** — the `ft4222` transport uses the SPI master plus GPIO3:

| Role | Signal | IC pin | UMFT4222EV |
|---|---|---|---|
| SCK | SCK | 8 | JP5.9 |
| MOSI | MOSI | 10 | JP5.7 |
| MISO | MISO | 9 | JP5.8 |
| RESET | GPIO3 | 16 | JP4.7 |

#### Module and eval-board headers

Complete header maps for the four boards this project meets most often, verified against the FTDI board datasheets (document numbers in the sources line below). Rows follow the connector pin order, so the scrambled runs — AC1 sitting before AC0 on the FT2232H, BD1 before BD0 on the FT4232H — are visible instead of surprising.

**FT2232H Mini Module — CN2 (channel A + ACBUS).** Bus-powered operation needs two strap sets: VBUS→VCC (CN3-1 to CN3-3) and V3V3→VIO (CN2-1/3/5 to CN2-11, CN2-21, CN3-12 and CN3-22).

| CN2 pin | Signal | Use in ftdude |
|---|---|---|
| 1 · 3 · 5 | V3V3 | 3.3 V output — strap to the VIO pins for bus power |
| 2 · 4 · 6 | GND | ground |
| 7 | AD0 | SCK (`mpsse`) · SWC (`lgt`, `lgtfast`) |
| 8 | RESET# | resets the FT2232H itself — **not** the target RESET |
| 9 | AD2 | MISO (`mpsse`) · RSTN (`lgt`) · SWD sense (`lgtfast`, bridged with AD1) |
| 10 | AD1 | MOSI (`mpsse`) · SWD (`lgt`) · SWD drive (`lgtfast`) |
| 11 · 21 | VIO | VCCIO feed (strap from V3V3) |
| 12 | AD3 | RESET (`mpsse`) · free (`lgt`) · RSTN (`lgtfast`) |
| 13 | AD5 | free — `--led 5` |
| 14 | AD4 | free — `--led 4` |
| 15 | AD7 | free — `--led 7` |
| 16 | AD6 | free — `--led 6` |
| 17 | AC1 | free — `--led ac1` |
| 18 | AC0 | free — `--led ac0` |
| 19 | AC3 | free — `--led ac3` |
| 20 | AC2 | free — `--led ac2` |
| 22 | AC4 | free — `--led ac4` |
| 23 | AC6 | free — `--led ac6` |
| 24 | AC5 | free — `--led ac5` |
| 25 | SUSPEND# | chip status output — not usable as an LED pin |
| 26 | AC7 | free — `--led ac7` |

**FT2232H Mini Module — CN3 (supply, EEPROM, channel B):**

| CN3 pin | Signal | Use in ftdude |
|---|---|---|
| 1 | VBUS | USB 5 V (output) — strap to CN3-3 for bus power |
| 2 · 4 | GND | ground |
| 3 | VCC | 5 V regulator input (from CN3-1 or an external supply) |
| 5 · 6 · 7 | CS · CLK · DATA | configuration EEPROM — leave unconnected |
| 8 | PWREN# | chip status output |
| 9–17 | BC7…BC0 | channel B ACBUS, entirely free: 9=BC7 10=BC6 11=BC5 13=BC4 14=BC3 15=BC2 16=BC1 17=BC0 |
| 12 · 22 | VIO | VCCIO feed (strap from V3V3) |
| 18–26 | BD7…BD0 | channel B ADBUS, entirely free (e.g. an independent LED): 18=BD7 19=BD6 20=BD5 21=BD4 23=BD3 24=BD2 25=BD1 26=BD0 |

**FT4232H Mini Module — CN2 (channels A and B).** Same bus-power straps as the FT2232H module: VBUS→VCC (CN3-1 to CN3-3), V3V3→VIO (CN2-1/3/5 to CN2-11, CN2-21, CN3-12 and CN3-22). There is no ACBUS on this chip — `--led ac*` is rejected at open; the LED pins are AD4–AD7.

| CN2 pin | Signal | Use in ftdude |
|---|---|---|
| 1 · 3 · 5 | V3V3 | 3.3 V output — strap to the VIO pins for bus power |
| 2 · 4 · 6 | GND | ground |
| 7 | AD0 | SCK (`mpsse`/`ft4232`) · SWC (`lgt`, `lgtfast`) |
| 8 | RESET# | resets the FT4232H itself — **not** the target RESET |
| 9 | AD2 | MISO (`mpsse`) · RSTN (`lgt`) · SWD sense (`lgtfast`, bridged with AD1) |
| 10 | AD1 | MOSI (`mpsse`) · SWD (`lgt`) · SWD drive (`lgtfast`) |
| 11 · 21 | VIO | VCCIO feed (strap from V3V3) |
| 12 | AD3 | RESET (`mpsse`) · free (`lgt`) · RSTN (`lgtfast`) |
| 13 | AD5 | free — `--led 5` |
| 14 | AD4 | free — `--led 4` |
| 15 | AD7 | free — `--led 7` |
| 16 | AD6 | free — `--led 6` |
| 17–24 · 26 | BD1…BD7 | channel B (MPSSE-capable), entirely free: 17=BD1 18=BD0 19=BD3 20=BD2 22=BD4 23=BD6 24=BD5 26=BD7 |
| 25 | SUSPEND# | chip status output |

**FT4232H Mini Module — CN3 (supply, EEPROM, channels C and D):**

| CN3 pin | Signal | Use in ftdude |
|---|---|---|
| 1 | VBUS | USB 5 V (output) — strap to CN3-3 for bus power |
| 2 · 4 | GND | ground |
| 3 | VCC | 5 V regulator input |
| 5 · 6 · 7 | CS · CLK · DATA | configuration EEPROM — leave unconnected |
| 8 | PWREN# | chip status output |
| 9–17 | DD7…DD0 | channel D (UART/bit-bang only), free: 9=DD7 10=DD6 11=DD5 13=DD4 14=DD3 15=DD2 16=DD1 17=DD0 |
| 12 · 22 | VIO | VCCIO feed (strap from V3V3) |
| 18–26 | CD7…CD0 | channel C (UART/bit-bang only), free: 18=CD7 19=CD6 20=CD5 21=CD4 23=CD3 24=CD2 25=CD1 26=CD0 |

**UMFT4222EV — JP5 (SPI side) and JP4 (GPIO side).** Mode 0 for ftdude: JP2 and JP3 both in position 2-3 (DCNF0 = DCNF1 = 0). Bus power: JP9 fitted (default); 3.3 V I/O: JP8 fitted (VOUT3V3→VCCIO).

| JP5 pin | Signal | Use in ftdude |
|---|---|---|
| 1 | VCCIO | I/O supply — fed from VOUT3V3 via JP8 |
| 2 | VOUT3V3 | 3.3 V output (≤ 100 mA in total) — target VCC, ICSP 2 |
| 3 · 6 · 10 · 12 | GND | ground — ICSP 6 |
| 4 | IO3 | quad-SPI bit 3 — free |
| 5 | IO2 | quad-SPI bit 2 — free |
| 7 | MOSI | MOSI (`ft4222`) — ICSP 4 |
| 8 | MISO | MISO (`ft4222`) — ICSP 1 |
| 9 | SCK | SCK (`ft4222`) — ICSP 3 |
| 11 | RESET# | resets the FT4222H itself — **not** the target RESET |

| JP4 pin | Signal | Use in ftdude |
|---|---|---|
| 1 | VBUS | USB 5 V (output) |
| 2 | VCCIN | chip supply — from VBUS via JP9 (default) |
| 3 · 8 · 12 | GND | ground |
| 4 | GPIO0 | SWC (`lgt4222`) · `--led g0` (`ft4222`) |
| 5 | GPIO1 | SWD (`lgt4222`) · `--led g1` (`ft4222`) |
| 6 | GPIO2 | RSTN (`lgt4222`) · `--led g2` (`ft4222`) — ships as SUSP_OUT, freed at open |
| 7 | GPIO3 | target RESET (`ft4222`, ICSP 5) · `--led g3` (`lgt4222`) |
| 9 | SS0O | hardware chip select — unused by ftdude |
| 10 | BCD_DET | battery-charger detect — free |
| 11 | SS | slave-select input — tie high in master mode per the datasheet |

**UM232R (24-pin DIP).** J2 fitted = bus powered (default); J1 in position 1-2 = 3.3 V I/O. The CBUS pins sit on the DIP pins — the UM232R has no on-board LEDs.

| DIP pin | Signal | Use in ftdude |
|---|---|---|
| 1 | TXD = D0 | SCK (`bitbang`) · SWC (`lgt232r`) — ICSP 3 |
| 2 | DTR# = D4 | free — `--led d4` |
| 3 | RTS# = D2 | MISO (`bitbang`) — ICSP 1 |
| 4 | VIO | I/O level; J1 1-2 = 3.3 V — target VCC tap, ICSP 2 |
| 5 | RXD = D1 | MOSI (`bitbang`) · SWD (`lgt232r`) — ICSP 4 |
| 6 | RI# = D7 | free — `--led d7` |
| 7 · 24 | GND | ground — ICSP 6 |
| 8 | DSR# = D5 | free — `--led d5` |
| 9 | DCD# = D6 | free — `--led d6` |
| 10 | CTS# = D3 | RESET (`bitbang`) · RSTN (`lgt232r`) — ICSP 5 |
| 11 | CB4 | CBUS4 — no `--led` (only c0–c3) |
| 12 | CB2 | `--led c2` (reprogram to I/O MODE first) |
| 13 | SLD | USB shield |
| 14 | USB | USB 5 V output |
| 15 · 21 | VCC | module supply rail |
| 16 · 17 | PU2 · PU1 | self-powered wiring only |
| 18 | CB3 | `--led c3` (reprogram to I/O MODE first) |
| 19 | 3V3 | 3.3 V output (≤ 50 mA) |
| 20 | RST# | resets the FT232R itself — **not** the target RESET |
| 22 | CB1 | `--led c1` — ships as RXLED# |
| 23 | CB0 | `--led c0` — ships as TXLED# |

#### SWD pin mapping (LGT8F328P)

The three `lgt*` routes use fixed lines (defined at the top of each transport source file):

| Route | SWC | SWD (bidirectional) | RSTN |
|---|---|---|---|
| `lgt` (MPSSE, H series only) | ADBUS0 | ADBUS1 | ADBUS2 |
| `lgtfast` (MPSSE, H series only) | ADBUS0 | ADBUS1 **+** ADBUS2 (bridged) | ADBUS3 |
| `lgt232r` (FT232R/RN) | D0 = TXD (SSOP pin 1, UM232R pin 1) | D1 = RXD (SSOP pin 5, UM232R pin 5) | D3 = CTS# (SSOP pin 11, UM232R pin 10) |
| `lgt4222` (FT4222H) | GPIO0 = pin 13 (JP4.4) | GPIO1 = pin 14 (JP4.5) | GPIO2 = pin 15 (JP4.6) |

`lgtfast` is the same protocol as `lgt` but reads flash through the MPSSE shift engine (one command per byte instead of one GPIO read per bit), so verify runs several times faster. The shift-in samples TDI (ADBUS2), which is why SWD is bridged across ADBUS1+ADBUS2 and RESET moves to ADBUS3 — a small rewire versus `lgt`. Writes stay GPIO-bitbanged and are unchanged. New in 1.7.0; hardware-verify a known image before relying on it. Best over a USB hub (direct laptop ports can glitch the unbuffered high-Z read windows).

For bare H-series chips, reuse the first three signal columns of the MPSSE table above (SCK column = SWC, MOSI column = SWD, MISO column = RSTN); ADBUS3 stays free. LGT-SWD runs on the H series only, not on the FT2232D. GPIO2 of the FT4222H ships configured as SUSP_OUT — ftdude frees the pin on open via `SetSuspendOut`.

Header maps for the FT2232H/FT4232H Mini Modules, the UMFT4222EV and the UM232R are above; other breakouts label their headers with the xDBUS signal names, so the role table is all you need there. The FT4233HP/FT4232HP and FT2233HP/FT2232HP IC pin numbers were not cross-checked here — see DS_FT4233HP / DS_FT2233HP, section 3.4. Sources: DS_FT232H, DS_FT2232H, DS_FT4232H (FT_000060), DS_FT2232D, FT233HP/FT232HP datasheet (FT_001484), DS_FT232RN, DS_FT245R(N), DS_FT4222H, AN_184 (FT_000507), DS_UMFT4222EV (FT_001057), DS_FT2232H_Mini_Module (FT_000114), DS_FT4232H_Mini_Module (FT_000115), DS_UM232R (FT_000051).

Pin bit assignments are defined at the top of each transport source file and are easy to change.

### Examples

```
# Auto-detect the FTDI, flash and verify (Intel-HEX)
ftdude -p m328p --flash blink.hex

# Explicit programmer and ISP clock; raw binary
ftdude -c c232hd -p m328p -B 1MHz --flash-bin firmware.bin

# Motorola S-record — dedicated flags (like --flash-bin)
ftdude -c c232hd -p m328p --flash-srec firmware.srec
ftdude -c c232hd -p m328p --dump-srec backup.srec

# ELF straight from avr-gcc — no objcopy needed (auto-detected, too)
ftdude -c c232hd -p m328p --flash firmware.elf

# Machine-readable NDJSON on stdout (human log on stderr) — for scripts/GUIs
ftdude -c lgt -p m328p --flash fw.hex --json

# Read a fuse (value to stdout), then set EESAVE by name
ftdude -c c232hd -p m328p -U hfuse:r:-:h
ftdude -c c232hd -p m328p --fuses-set EESAVE=0

# Dump flash to a file, dry-run a write, list all parts
ftdude -c c232hd -p m328p --dump backup.hex
ftdude -c c232hd -p m328p -n --flash new.hex
ftdude -c mpsse -p m328p --id --trace       # raw transport byte trace (debug)
ftdude -c lgt -p m328p --id                 # LGT: SWDID, lock state, GUID (non-destructive)
ftdude -c lgt -p m328p --dump out.hex -F    # LGT: break read-protection (erases 1st KB), recover 0x400..
ftdude -c lgt -p m328p --crack              # LGT: same crack, standalone (erases 1st KB)
ftdude -p ?
```

### Verbosity and tracing

ftdude has three output levels:

| Level | Flags | What you get |
|---|---|---|
| 0 | *(default)* | status and errors only |
| 1 | `-v` | protocol diagnostics: ISP connect attempts, bitbang read-phase calibration (`RD_DELAY`) |
| 2 | `-vv` / `--trace` | additionally a raw byte trace of every transport transfer |

`-v` stacks generically (`-v -v`, `-vvv`, `-vvvv` all work; levels above 2
currently behave like 2), and `--trace` simply raises the level to 2 — use
whichever reads better.

The trace shows every write to (`>>`) and read from (`<<`) the FTDI driver,
tagged per transport (`mpsse`, `bitbang`, `ft4222`, `swd-mpsse`,
`swd-bitbang`). Annotated real capture of `--id` against an ATmega328P on an
FT232H:

```
[mpsse >>] aa                          MPSSE sync probe
[mpsse >>] 8a 97 8d 86 ef 00 80 08 0b  clock init + pin setup (an FT2232D omits 8a/97/8d)
[mpsse >>] 31 03 00 ac 53 00 00        4-byte SPI frame: AVR-ISP programming enable
[mpsse <<] ff ff 53 00                 echoed 53 in byte 3 -> target is in ISP mode
[mpsse >>] 31 03 00 30 00 00 00        read signature byte 0
[mpsse <<] 00 30 00 1e                 reply carries the data in the last byte (1E)
```

Transfers longer than 32 bytes are truncated with a remainder counter
(`... (+n)`); `[ft4222 rs]` lines mark `/RESET` GPIO changes on the FT4222;
`lgt4222` is deliberately untraced (GPIO wiggling, no byte stream). Most
useful when bringing up a new chip or wiring: compare a failing trace
against the healthy capture above.

## avrdude compatibility

ftdude speaks the avrdude CLI **for its domain** (classic AVRs over ISP): `-c/-p/-P`, `-U mem:op:file:fmt`, formats `a`/`i`/`r`/`s`/`e`/`h`/`d`/`b`/`o`/`m`, `-e/-D/-n/-q/-F/-V/-v`, `-B` (ISP clock), multiple `-U`, stdout/stderr separation, `-p ?` / `-c ?`. `-b <baud>` is accepted and ignored.

**Input format is auto-detected** from the file contents: the ELF magic -> ELF, `:` -> Intel-HEX, `S`+digit -> S-record, otherwise raw binary. So `--flash` / `--verify` and `-U ...:w`/`:v` accept any of the three with no suffix; force one with `:i`/`:r`/`:s` (or `--flash-bin` / `--flash-srec`). Output defaults to Intel-HEX.

**Deliberately out of scope** (ftdude is FTDI + LGT, ISP + SWD):

- Non-FTDI programmers (JTAG-ICE, PICkit / SNAP / Atmel-ICE, USBasp, serial Arduino-as-ISP, ...)
- UPDI / PDI / TPI (AVR-0/1/2, Xmega, newer ATtiny)
- Terminal mode (`-t`), config file (`-C` / avrdude.conf), the avrdude GUI
- High-voltage programming, `-x` hardware-specific parameters

Because of this, ftdude will **not** work as a drop-in behind AVRDUDESS, which drives the real avrdude with `-C avrdude.conf` and avrdude's own programmer IDs.

## Known limitations

- **The LGT8F328P has no standard SPI-ISP** — its native interface is SWD/SWC. Use the `lgt*` transports for LGT parts; the SPI transports (`mpsse` / `bitbang` / `ft4222`) are for genuine AVRs.
- **The LGT8F328P re-locks on every reset — there is no non-destructive flash read.** A fresh SWD session always sees the chip locked (SWDID `0x3E`); the transient `0x3F` only exists *within* a session after unlocking and does not survive a reset or power-cycle (hardware-confirmed). `--id` reads the SWDID and GUID non-destructively. Reading flash back requires breaking the read protection via `--crack` (or `-F`), which **erases the first 1 KB (0x000–0x3FF)** by chip design and recovers `0x400..`; the first page reads as erased. `--flash` always full-erases and writes. So "flash now, dump later in a separate run" cannot be non-destructive on this silicon — verify within the same flash session instead.
- **`lgt4222`** is the slow "for the honour" route (~50 B/s): writing works, but verify is unreliable and address 0x00FF loses bit 0. Use `--flash --no-verify`, and `-c lgt` / `-c lgt232r` for guaranteed-correct flashing.
- **The LGT-SWD clock is fixed** (bit-banged); `--sck` has no effect there.
- **LGT-SWD requires an H-series chip** (FT232H / FT2232H / FT4232H / HP). The SWD init sends H-only MPSSE commands, so it will not work on an FT2232D.
- **HP-series autodetect needs a current D2XX driver**; with an older driver the chips still work via an explicit `-c mpsse`.
- **FT232RN and FT245R/RN have no dedicated D2XX type code.** The RN parts identify as FT232R (drop-in); if enumeration reports an unknown type, use `-c bitbang` explicitly.

## Testing

**Unit tests** (no hardware, via CTest):

```
cmake --build build
ctest --test-dir build
```

**Hardware test suite** (a real chip on a C232HD) — a cross-platform Python runner and an equivalent PowerShell one, both with automatic backup and restore:

```
cd test/hardware
python hw_test.py --ftdude ../../build/Debug/ftdude.exe
# or:  .\hw_test.ps1 -Ftdude ..\..\build\Debug\ftdude.exe
```

See `test/hardware/README.md` for details and safety notes.

## Roadmap

- [x] avrdude-style `-U`, EEPROM, fuse decode, raw binary, `-D` / `-n` / `-q` / `-B`
- [x] Cross-platform hardware and unit test suites
- [x] Motorola S-record (`:s`) read/write — data records S1/S2/S3 (1.8.0-alpha.2)
- [x] Read the LGT ID/config region: `--id` reports SWDID, lock state and GUID non-destructively. The factory trim values (RCMCAL/RCKCAL/VCAL) live in a hardware-loaded info block, are not addressable over SWD, and survive the chip erase. Flash read-back requires `--crack` (sacrifices the first 1 KB).
- [x] Multi-level verbosity (`-v` protocol debug, `-vv` / `--trace` raw transport byte trace)
- [x] `--led` status LED on every transport: MPSSE low byte (AD4–7) and high byte (AC0–7), FT232R sync-bitbang (D4–7), FT4222 GPIO (1.8.0-alpha.7)
- [x] Phase-specific LED patterns — erase/write/verify/read distinguishable, error latches — via the flash layer's `set_led` hook (1.8.0-alpha.8)
- [x] Experimental `c0-c3` CBUS bus for the on-board LEDs of FT232R boards (CBUS bit-bang 0x20; coexistence with sync bit-bang pending bench verdict) (1.8.0-alpha.9)

## Contributing

Contributions are welcome. Fork the repo, create a feature branch, commit, and open a pull request:

1. Fork the project
2. Create your feature branch (`git checkout -b feature/amazing`)
3. Commit your changes (`git commit -m 'Add amazing feature'`)
4. Push to the branch (`git push origin feature/amazing`)
5. Open a pull request

## Licence

Distributed under the **MIT Licence**. See [`LICENSE`](LICENSE) for the full text.

## Acknowledgments

- [avrdude](https://github.com/avrdudes/avrdude) — the CLI conventions ftdude follows
- [avr-libc](https://github.com/avrdudes/avr-libc) — the fuse-bit definitions the decode tables are generated from
- [dbuezas/lgt8fx](https://github.com/dbuezas/lgt8fx) — LGT8F328P board support and SWD reference
- [Flipper Zero](https://github.com/flipperdevices/flipperzero-firmware) — AVR-ISP FAP groundwork
