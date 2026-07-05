# ftdude

*An avrdude-style command-line flasher for FTDI and LGT programmers.*

![C11](https://img.shields.io/badge/C-11-00599C?logo=c&logoColor=white)
![CMake](https://img.shields.io/badge/CMake-3.15+-064F8C?logo=cmake&logoColor=white)
![Platform](https://img.shields.io/badge/platform-Windows%20|%20Linux%20|%20macOS-4c4c4c)
![Version](https://img.shields.io/badge/version-1.0.0-success)
![Licence](https://img.shields.io/badge/licence-MIT-blue)

[About](#about-the-project) · [Getting Started](#getting-started) · [Usage](#usage) · [Deutsch](LIESMICH.md)

## Table of contents

- [About the project](#about-the-project) — [Built with](#built-with) · [Features](#features)
- [Getting started](#getting-started) — [Prerequisites](#prerequisites) · [Build](#build)
- [Usage](#usage) — [Programmers](#programmers--c) · [Wiring](#wiring) · [Examples](#examples)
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

- An FTDI-based interface: an **FT232H cable (e.g. C232HD)**, an FT2232H, an FT232R / UM232R, or a UMFT4222EV board.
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

Convenience flags: `--flash` / `--verify` / `--dump` (Intel-HEX), `--flash-bin` / `--dump-bin` (raw binary), `--eeprom` / `--eeprom-verify` / `--eeprom-dump`, `--fuses`, `--fuses-set NAME=0|1 …`, `--id`, `--erase`. Plus `-D` (no auto-erase), `-n` (dry-run), `-q` (quiet), `-B <clock>`.

### Programmers (`-c`)

| `-c` | Transport |
|------|-----------|
| `mpsse` / `c232hd` / `ft2232` | AVR-ISP via MPSSE-SPI (FT2232H / C232HD / FT232H) |
| `bitbang` / `um232r` / `ft232r` | AVR-ISP via FT232R sync-bitbang |
| `ft4222` | AVR-ISP via FT4222 hardware SPI |
| `lgt` / `c232hd_lgt` | LGT8F328P via SWD (MPSSE-GPIO) |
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

#### Other transports

- **`bitbang` — FT232R / UM232R to AVR ICSP:** TXD(D0)=SCK->3, RXD(D1)=MOSI->4, RTS#(D2)=MISO->1, CTS#(D3)=RESET->5, VIO->2 (VCC), GND->6. FT232R bitbang caps at roughly 0.5-1 MHz SCK.
- **`ft4222` — UMFT4222EV (Mode 0) to AVR ICSP, 3.3 V:** JP5.9=SCK->3, JP5.7=MOSI->4, JP5.8=MISO->1, JP4.7=GPIO3=RESET->5, JP5.2=VOUT3V3->2 (VCC), JP4.3=GND->6. Set jumper JP8 1-2 for 3.3 V I/O.
- **`lgt` — C232HD to LGT8F328P (SWD):** orange=SWC, yellow=SWD (bidirectional), green=RSTN, red=VCC, black=GND.

Pin bit assignments are defined at the top of each transport source file and are easy to change.

### Examples

```
# Auto-detect the FTDI, flash and verify (Intel-HEX)
ftdude -p m328p --flash blink.hex

# Explicit programmer and ISP clock; raw binary
ftdude -c c232hd -p m328p -B 1MHz --flash-bin firmware.bin

# Read a fuse (value to stdout), then set EESAVE by name
ftdude -c c232hd -p m328p -U hfuse:r:-:h
ftdude -c c232hd -p m328p --fuses-set EESAVE=0

# Dump flash to a file, dry-run a write, list all parts
ftdude -c c232hd -p m328p --dump backup.hex
ftdude -c c232hd -p m328p -n --flash new.hex
ftdude -p ?
```

## avrdude compatibility

ftdude speaks the avrdude CLI **for its domain** (classic AVRs over ISP): `-c/-p/-P`, `-U mem:op:file:fmt`, formats `i`/`r`/`h`/`d`/`b`/`o`/`m`, `-e/-D/-n/-q/-F/-V/-v`, `-B` (ISP clock), multiple `-U`, stdout/stderr separation, `-p ?` / `-c ?`. `-b <baud>` is accepted and ignored.

**Deliberately out of scope** (ftdude is FTDI + LGT, ISP + SWD):

- Non-FTDI programmers (JTAG-ICE, PICkit / SNAP / Atmel-ICE, USBasp, serial Arduino-as-ISP, ...)
- UPDI / PDI / TPI (AVR-0/1/2, Xmega, newer ATtiny)
- Terminal mode (`-t`), config file (`-C` / avrdude.conf), ELF input (`:e`), the avrdude GUI
- High-voltage programming, `-x` hardware-specific parameters

Because of this, ftdude will **not** work as a drop-in behind AVRDUDESS, which drives the real avrdude with `-C avrdude.conf` and avrdude's own programmer IDs.

## Known limitations

- **The LGT8F328P has no standard SPI-ISP** — its native interface is SWD/SWC. Use the `lgt*` transports for LGT parts; the SPI transports (`mpsse` / `bitbang` / `ft4222`) are for genuine AVRs.
- **LGT dump/read is not non-destructive** — unlock always erases, so `--dump` is refused for LGT; `--id` reads only the SWDID, and verify works only right after flashing in the same session.
- **`lgt4222`** is the slow "for the honour" route (~50 B/s): writing works, but verify is unreliable and address 0x00FF loses bit 0. Use `--flash --no-verify`, and `-c lgt` / `-c lgt232r` for guaranteed-correct flashing.
- **The LGT-SWD clock is fixed** (bit-banged); `--sck` has no effect there.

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
- [ ] Optional Motorola S-record (`:s`) support
- [ ] Read the LGT calibration / config region
- [ ] Multi-level verbosity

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
