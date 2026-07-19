# Changelog — ftdude

Versioning: [SemVer 2.0.0]. The API surface covers the CLI (flags, `-c` names,
output formats), the supported-hardware matrix, and the wiring contracts
documented in the README.

[SemVer 2.0.0]: https://semver.org/spec/v2.0.0.html

## 1.8.0 — 2026-07-19

First stable 1.8.0 — the 1.8.0-alpha.1–12 pre-releases below build up to this
cut; all features are hardware-verified. Highlights over the previous stable:
the `--led` status LED on every transport with phase patterns, Motorola
S-record / ELF / auto-detect input formats, machine-readable `--json`,
`--version`, and (added in alpha.9, removed in alpha.12 after a bench verdict)
the FT232R CBUS experiment. This final cut also greatly expands the examples.
The default build stays byte-identical when `--led` is absent.

- **`### Examples` greatly expanded (README + LIESMICH).** Every command from
  `--help` now appears at least once, grouped by task: flash / verify / read,
  all file formats (Intel HEX, raw binary, Motorola S-record, ELF, and the
  avrdude-style `-U mem:op:file:fmt`), fuses, EEPROM, signature / erase /
  listings, the status LED per bus, and `-v` / `--trace` debugging.
- **Chip-specific recipes added:** FT2232H / FT4232H channel B via `-P`,
  FT2232C/D (12 MHz MPSSE base), FT245R (SPI on D0..D3), FT4222H hardware SPI,
  and the LGT8F328P routes (`lgt`, `lgtfast`, `lgt232r`, `lgt4222`).

## 1.8.0-alpha.12 — 2026-07-19 (removal, pre-release)

Bench verdict on the experimental FT232R CBUS LED: removed.

- **`--led c0-c3` (FT232R CBUS) removed.** On the FT232R, CBUS bit-bang
  (`FT_SetBitMode` 0x20) is mutually exclusive with the sync-bitbang mode
  (0x04) that carries ISP — switching to CBUS to drive the on-board LED drops
  the sync-bitbang engine (and RESET with it), so programming enter/verify
  fails at the first LED write (all-zero reads, no 0x53 echo). Confirmed on
  hardware; an FT232R architecture limit, not a tuning issue.
- Passing `--led c0-c3` now prints a one-line pointer to use `d4-d7` instead.
- Removed the CBUS code path: `bitbang`/`lgt232r` apply branch, `LED_BUS_CBUS`,
  `led_cbus_mask()`, the `FT_BITMODE_CBUS_BITBANG` compat shim, and the now
  unused `ftdi_compat.h` include in both bitbang backends. Default build stays
  byte-identical when `--led` is absent.
- Docs (README.md/LIESMICH.md): CBUS section rewritten as a transparent
  "removed" note; per-interface table, `--led` summary, UM232R header table
  and roadmap updated; the "(experimental)" tag dropped from the status-LED
  heading. The solderless on-board-LED option remains only on FT2232H/breakout
  boards (LED on an ACBUS or second-channel pin, in-band via MPSSE).

## 1.8.0-alpha.11 — 2026-07-19 (docs only, pre-release)

Reformat of the alpha.10 header maps into the C232HD column scheme, plus
schematic pin-location sketches. No code change beyond the version string.

- **Header tables reshaped** to match the "Full C232HD wire ↔ ADBUS reference"
  style: one role column per transport (`mpsse`/`lgt`/`lgtfast`,
  `ft4222`/`lgt4222`, `bitbang`/`lgt232r`), with `free`/`—` cells. Every
  connector pin now appears individually under its **real** designation
  (`CN2-7`, `CN3-9`, `JP5-1`, DIP pins), rows in connector order so the
  scrambled AC/BD runs stay visible.
- **All possible channels documented:** FT2232H channel B (CN3) and FT4232H
  channels A+B (both on CN2) shown with their MPSSE-ISP roles, selected via
  `-P <index>`; FT4232H channels C+D (CN3) marked out-of-reach (UART/bit-bang
  only, no MPSSE).
- **New sketches "Schematic pinouts":** ASCII pin-location diagrams for the
  6-pin AVR ICSP header, the Arduino Nano (SCK/MISO/MOSI + on-board ICSP) and
  an LGT8F328P Nano-style board (SWC/SWD programming, with a vendor-silk
  caveat).

## 1.8.0-alpha.10 — 2026-07-19 (docs only, pre-release)

Complete header maps for the common eval boards — no code changes beyond the
version string.

- **New README/LIESMICH section "Module and eval-board headers":** full pin
  tables for the FT2232H Mini Module (CN2/CN3), the FT4232H Mini Module
  (CN2/CN3), the UMFT4222EV (JP4/JP5 plus mode-0 and power jumpers) and the
  UM232R (24-pin DIP), each annotated with the ftdude role per transport and
  the matching `--led` pin.
- **Verified against** DS_FT2232H_Mini_Module (FT_000114),
  DS_FT4232H_Mini_Module (FT_000115), DS_UMFT4222EV (FT_001057) and
  DS_UM232R (FT_000051). Bus-power straps, the scrambled AC/BD pin runs on
  the Mini-Module headers and the chip-reset-vs-target-reset pitfalls are
  called out per board; sources list extended accordingly.

## 1.8.0-alpha.9 — 2026-07-09 (MINOR, pre-release, EXPERIMENTAL)

New `c0-c3` bus: the on-board LEDs of FT232R adapter boards, no soldering.

- **New pin spec `c0-c3`** on the FT232R transports (`bitbang`, `lgt232r`):
  drives CBUS0–3 via CBUS bit-bang (`FT_SetBitMode` mode 0x20) — on most
  boards CBUS0/CBUS1 are the on-board TX/RX LEDs. Rejected at open on every
  other transport.
- **Prerequisite (FT_Prog):** set the CBUS pin from its factory function
  (TXLED#/RXLED#) to **I/O MODE** in the EEPROM; back up the EEPROM first.
- **Mechanics:** apply-only bus (no ride-along — CBUS is outside the data
  path); idle heartbeat decimated to 1/1024 (a toggle costs its own USB
  command and lands amid heavily batched waveforms); the alpha.8 phase
  patterns carry the display.
- **EXPERIMENTAL:** FTDI documents CBUS bit-bang as concurrent with the
  UART only; coexistence with sync bit-bang is unspecified. Failure mode is
  loud (enter/verify fails at the first LED switch), not silent. Plan B if
  the bench says no: re-assert sync bit-bang after every CBUS write. Test
  on a sacrificial chip first.
- `led_cbus_mask()` (dir nibble | value nibble) unit-tested in
  `test/led_test.c` (parser, masks, 1/1024 divider); guarded
  `FT_BITMODE_CBUS_BITBANG` fallback in `ftdi_compat.h` for older headers.

## 1.8.0-alpha.8 — 2026-07-08 (MINOR, pre-release)

Phase-specific LED patterns: erase, write, verify and read are now
distinguishable at a glance on the bench.

- **New `set_led` hook in the flash layer:** `flash_set_led(hook)` (flash.h);
  the flash/EEPROM write/read/verify paths report phase changes (`FLASH_PH_*`)
  and one pulse per page/chunk. Hook unset (default) = no-op, so the layer
  stays LED-agnostic; `main.c` bridges it to the LED module.
- **Patterns:** erase = solid on; write = one toggle per page; verify = half
  rate (every 2nd chunk); read = quarter rate. A successful run ends with the
  LED dark (`DONE`); a verify mismatch latches it on (`ERROR`) until the run
  ends. Outside these operations the alpha.1 activity heartbeat remains.
- **Unit-tested standalone** (`test/led_test.c`, no SDK needed): parser, masks,
  per-bus heartbeat dividers, all patterns, the ERROR latch, and the off state
  (no apply calls, masks 0 — byte-identical default).
- **New `--version`:** prints `ftdude v<version>` on stdout and exits (closes a
  gap against the project-wide CLI convention; the banner alone required a run).

## 1.8.0-alpha.7 — 2026-07-08 (MINOR, pre-release)

Completes `--led` across every transport; the MPSSE low byte from alpha.1 is
no longer the only path.

- **New pin spec:** `--led 4-7` / `ad4-ad7` (MPSSE ADBUS, as before),
  `ac0-ac7` (MPSSE ACBUS via *Set Data Bits High Byte* 0x82), `d4-d7`
  (FT232R sync-bitbang, free bits D4..D7), `g0-g3` (FT4222 GPIO —
  `ft4222`: g0–g2, GPIO3 is RESET; `lgt4222`: g3 only).
- **Mechanics:** ride-along masks keep the pin consistent in every command the
  backends send anyway (MPSSE 0x80, bitbang waveform bytes); an apply callback
  registered per backend actively pushes state changes where no such command
  flows (ISP paging, ACBUS 0x82, FT4222 GPIO write). The heartbeat is decimated
  on buses where a toggle costs its own command (ACBUS 1/8, GPIO 1/32).
- **Validation at open:** `ac*` is rejected on chips without a high byte
  (FT4232H/HA/HP) and limited to AC0–3 on the FT2232D
  (`ftdi_led_check_mpsse()`, high-byte capability macros in `ftdi_compat.h`);
  each backend rejects pin specs it cannot drive, with a clear message.
- Default build stays **byte-identical** without `--led` (masks 0, apply never
  invoked, no extra commands).

## 1.8.0-alpha.6 — 2026-07-08 (MINOR, pre-release)

Adds a machine-readable JSON output mode -- the clean seam for scripts and a
future GUI.

- **New `--json`:** emits NDJSON result objects on stdout (one per line) while the
  human log stays on stderr. Events: `signature`, `flash` (write/verify/read for
  flash and eeprom, with `bytes`/`verified`/`result`), `fuse` (read/write/verify),
  `progress` (`phase`/`done`/`total`/`pct`, streamed from the write/verify loop),
  `erase`, `crack`, and a final `done`. Strings are JSON-escaped.
- In this mode stdout carries only JSON: the stderr progress bar is suppressed and
  fuse/signature values that would go to stdout become JSON instead. Dumping to
  stdout (`-U ...:r:-`) is not supported together with `--json` -- dump to a file.
- **New `src/common/json.{c,h}`** (`json_str` escaper); `flash.c` emits the progress
  events, `main.c` the per-operation results.

## 1.8.0-alpha.5 — 2026-07-08 (MINOR, pre-release)

Reads ELF input directly, so avr-gcc output can be flashed without an objcopy
step. Auto-detect covers it too.

- **New format `e` (ELF, input only):** parses an ELF32 little-endian object and
  loads its `PT_LOAD` segments at their physical address (`p_paddr`, the AVR
  flash LMA). Use `--flash-elf file`, `-U flash:w:file:e`, or just `--flash file`
  (auto-detected via the ELF magic). Output cannot be ELF; dumping still defaults
  to Intel-HEX.
- **Auto-detect** now recognises the ELF magic (`7F 45 4C 46`) ahead of the text
  formats.
- **New `src/common/elf.c`** (declared in `ihex.h`); `load_input()` and the format
  whitelist gain `e`. Verified against a hand-built two-segment ELF.

## 1.8.0-alpha.4 — 2026-07-08 (MINOR, pre-release)

Auto-detects the input file format from its contents, so a format suffix is no
longer needed on input.

- **Auto-detect on input (new default):** reading a file for write/verify now
  sniffs the format -- `:` -> Intel-HEX, `S`+digit -> Motorola S-record,
  otherwise raw binary. `--flash` / `--verify` and `-U ...:w`/`:v` accept any of
  the three with no suffix. An explicit `:i`/`:r`/`:s` (or `--flash-bin` /
  `--flash-srec`) still forces a format; output still defaults to Intel-HEX.
- **New format code `a`** (auto), accepted in the `fmt` field and the whitelist.
- **New `fmt_sniff()` in `ihex.c`** (declared in `ihex.h`); `main.c` routes input
  loads through a `load_input()` helper.

## 1.8.0-alpha.3 — 2026-07-08 (MINOR, pre-release)

Adds dedicated convenience flags for the S-record format, mirroring the
raw-binary pair.

- **New `--flash-srec <file>` / `--dump-srec <file>`:** shorthand for
  `-U flash:w:file:s` / `-U flash:r:file:s`, parallel to `--flash-bin` /
  `--dump-bin`. Documented in `--help` and the README/LIESMICH convenience-flag
  lists and examples.

## 1.8.0-alpha.2 — 2026-07-08 (MINOR, pre-release)

Adds Motorola S-record as a file format. Still a pre-release of 1.8.0 (the
`--led` support from alpha.1 remains partial).

- **New format `s` (Motorola S-record):** read and write, alongside Intel HEX
  (`i`) and raw binary (`r`) — e.g. `-U flash:w:fw.srec:s` / `-U flash:r:out.srec:s`.
  On read, data records S1/S2/S3 (16/24/32-bit addresses) are parsed; on write the
  address width is chosen from the top address (S1/S2/S3 with matching S9/S8/S7
  terminator, plus an S0 header and an S5 record count). Host round-trip verified
  for the S1 and S2 paths.
- **New `src/common/srec.c`:** mirrors `ihex.c`, declared in `ihex.h`. The format
  whitelist in `cli.c` and the `--help` / README format lists gain `s`.

## 1.8.0-alpha.1 — 2026-07-08 (MINOR, pre-release)

Adds an optional status LED and documents the LED wiring. Pre-release: the LED
support currently covers only the MPSSE low-byte path, so the compatibility
promise of the eventual 1.8.0 is not yet fully met.

- **New `--led <adbus>` (pins 4-7):** drives a status LED on a free ADBUS pin via
  the MPSSE *Set Data Bits Low Byte* word, as an activity heartbeat. Most visible
  on the bit-banged `lgt`/`lgtfast` routes; covers `mpsse`/`ft2232`/`ft4232`/
  `ft2232d`. **Default build is byte-identical when `--led` is absent** — the LED
  masks are zero, so the emitted low-byte stream is unchanged.
- **New `src/common/led.{c,h}`:** small LED-state module (`led_config`, `led_set`,
  `led_toggle`, `led_dir_mask`, `led_val_mask`), woven into `mpsse_spi`,
  `mpsse_swd` and `mpsse_fast_swd`.
- **Docs:** README/LIESMICH gain the full C232HD wire-to-ADBUS reference table, a
  Status-LED section (the stock TX/RX LEDs are UART-only and cannot indicate
  MPSSE flashing; grey/AD4 is the free DIY pin; breakout boards expose ACBUS on
  headers), a per-interface status-LED overview, and the `--led` implementation
  plan.
- **Not yet wired (planned for 1.8.0):** ACBUS high byte on H-series breakouts,
  FT232R sync-bitbang, the FT4222 GPIO path, and explicit per-phase LED patterns
  (distinct erase/write/verify) via a `set_led` hook in the flash layer.

## 1.7.0 — 2026-07-07 (MINOR)

Adds a fast LGT verify path — a new transport that keeps the GPIO-bitbang writes
but reads flash through the MPSSE shift engine.

- **New `-c lgtfast`:** same LGT-SWD protocol and the same GPIO-bitbang writes as
  `-c lgt`, but the read path uses one MPSSE shift-in command per byte instead of
  one GPIO read per bit — verify runs several times faster. Ported from a
  hardware-verified standalone experiment (`ft2232_lgtisp_fast`).
- **Wiring differs from `lgt`:** the shift-in samples TDI (ADBUS2), so SWD is
  bridged across ADBUS1 (drive) + ADBUS2 (sense) and RESET moves to ADBUS3. No
  series resistor. Documented in the README/LIESMICH wiring and SWD-mapping
  tables.
- **Transport abstraction:** `SwdXport` gains one optional primitive,
  `shin(nbits)` (hardware shift-in). `rb_cmd()` uses it when a backend provides
  it and otherwise falls back to the per-bit GPIO sample loop — the existing
  `lgt`/`lgt232r`/`lgt4222` backends are unchanged.
- **Notes:** 2-phase clocking, shift divisor default 150 (~200 kHz; edge ~90);
  the read edge (−ve/+ve) is chosen via the existing `nphase`/`setphase`
  mechanism during SWDID detection. Best over a USB hub — direct laptop ports
  can glitch the unbuffered high-Z read windows. Bench-verify a known image.

## 1.6.0 — 2026-07-06 (MINOR)

Corrects the LGT lock model of 1.4.0/1.5.0 after hardware testing, and adds a
recovery read.

- **Hardware finding:** the LGT8F328P re-locks on *every* reset. The `0x3F`
  ("unlocked") SWDID is only an in-session state after the unlock sequence; a
  fresh invocation — even right after a successful `--flash`, and across a
  power-cycle — always reads `0x3E` (verified on real hardware). The GUID,
  by contrast, is stable and readable while locked without any unlock.
- **Retraction:** 1.4.0's "read-only session / non-destructive dump on 0x3F"
  and 1.5.0's `--unlock` were based on the wrong assumption that `0x3F`
  persists. There is no non-destructive flash read on this chip.
- The port had silently dropped LGTISP's `crack()` path (used it as a full
  erase). Restored: `SWD_UnLock(0)` now performs `crack()` — it breaks the
  read protection by **erasing the first 1 KB (0x000-0x3FF)** and leaves the
  rest readable, exactly as the reference does.
- `--dump` / `--verify` on a locked LGT are now gated: without acknowledgment
  they refuse (with an explanation); with `--crack` or `-F` they crack (loud
  warning), read `0x400..`, and report the first page as erased.
- `--unlock` (1.5.0) is renamed to **`--crack`** and honestly documented as a
  1 KB-sacrificing read-enable; standalone it cracks and notes that the chip
  re-locks on reset. Removing `--unlock` is a same-day, pre-tag correction.
- `--id` no longer attempts any unlock to read the GUID (it never needed one).
- Verified: clean build (0 warnings), CTest 1/1, mock suite 29/29; all new
  CLI gates against the stub (refusal without -F, warning with -F, standalone
  `--crack`, non-LGT rejection, dry-run). The crack read itself (0x400.. data,
  first-page-erased) awaits a locked chip on the bench.

## 1.4.0 — 2026-07-06 (MINOR)

LGT ID/config region and non-destructive reads.

- `--id` on the `lgt*` transports now reports the full 4-byte **SWDID**, the
  lock state (0x3E locked / 0x3F unlocked) and the 32-bit **GUID** (SWD
  command 0xA8, ported from LGTISP). Hardware-verified: the GUID is freely
  readable even on locked chips (0x3E) -- no unlock, no erase.
  (Note: the read-only/non-destructive-dump behaviour introduced here was
  based on a wrong assumption and is corrected in 1.6.0 — see below.)
- Research outcome (databook v1.0.5, LGTISP, lgt8fx core): the factory trim
  values (RCMCAL/RCKCAL/VCAL) live in a hardware-loaded info block that is
  not addressable over SWD; they are re-loaded on every reset and survive
  the chip erase. The SWD-accessible config/ID surface is SWDID + GUID.
- Verified: clean build (0 warnings), CTest 1/1, mock suite 29/29; stub
  smoke tests (no-target paths). NOT yet tested against a real LGT8F328P —
  the 0xA8 GUID timing and the 0x3F read-only dump await hardware.

## 1.3.0 — 2026-07-06 (MINOR)

Trace ergonomics (first field feedback from 1.2.0 on real hardware).

- New `--trace` alias: same effect as `-vv` (raises the level to 2), reads
  better in scripts and docs.
- `-v` stacking is now generic: `-vv`, `-vvv`, `-vvvv`, ... are all accepted
  (avrdude muscle memory); levels beyond 2 currently behave like 2.
- README/LIESMICH: new "Verbosity and tracing" section — level table, trace
  anatomy, and an annotated real-hardware capture (FT232H + ATmega328P).
- README/LIESMICH: bare-chip pinouts extended — FT4222H (QFN-32, SPI +
  GPIO3) and a dedicated SWD pin-mapping table for all three `lgt*` routes
  (ADBUS0-2 / D0+D1+D3 / GPIO0-2), verified against the transport sources
  and DS_FT4222H / AN_184.
- Verified: clean build (0 warnings), CTest 1/1, mock suite 29/29;
  `--trace` == `-vv` == `-v -v` (identical trace output), `-vvvv` accepted,
  `-vx` still rejected as unknown.

## 1.2.0 — 2026-07-06 (MINOR)

Multi-level verbosity.

- `-v` is now a level: once = protocol debug (unchanged behaviour), twice or
  `-vv` = additionally trace every raw transport transfer as a hex dump with
  direction markers (`[mpsse >>] aa`, `[mpsse <<] fa ...`).
- Instrumented transports: `mpsse`, `bitbang`, `ft4222` (incl. `/RESET`
  GPIO lines), `swd-mpsse` (`-c lgt`), `swd-bitbang` (`-c lgt232r`).
  `lgt4222` is deliberately untraced (GPIO wiggling, no byte stream).
- Transfers longer than 32 bytes are truncated with a remainder counter.
- Verified: clean build (0 warnings), CTest 1/1, mock suite 29/29; trace
  output validated per level and per transport against the D2XX stub,
  including a byte-identical cross-check against an instrumented stub on
  the FT2232D path (no 0x8A/0x97/0x8D in the trace).

## 1.1.0 — 2026-07-06 (MINOR)

Broader FTDI chip coverage; no breaking changes.

- **New autodetect + `-c` coverage (MPSSE):** FT4232H / FT4232HA (channel A by
  default, channel B via `-P`), the full USB-PD HP series (FT232HP, FT233HP,
  FT2232HP, FT2233HP, FT4232HP, FT4233HP), FT2232HA, and the FT2232C/D.
- **FT2232D clock path:** the MPSSE init no longer sends the H-only commands
  (0x8A/0x97/0x8D) on a 2232D and computes the divisor from the 12 MHz base
  clock (SCK capped at 6 MHz). Verified at byte level against an instrumented
  D2XX stub.
- **Bitbang family widened:** FT245R / FT245RN and FT232RN documented and
  aliased (`-c ft245r`); RN parts identify via the FT232R type code (drop-in).
- **Multi-channel enumeration:** channels B..D of multi-port chips are now
  skipped in autodetect/listing (channel A is the programming channel).
- New `-c` aliases: `ft4232`, `ft2232d`, `ft245r`.
- New `src/ftdi/ftdi_compat.h` with fallback defines for older D2XX headers;
  the syntax-check stub header now mirrors the official device enum values.
- README/LIESMICH: bare-chip pinout tables (MPSSE + bitbang families),
  FT2232D reversed-pin-order warning, new limitations (LGT-SWD is H-series
  only; HP autodetect needs a current D2XX driver).
- The mock target for the hardware suite now lives in the repo as
  `test/hardware/mock_ftdude.py` (previously a loose helper), so the 29-test
  suite is reproducible anywhere: `hw_test.py --ftdude ./mock_ftdude.py --yes`.
- Verified: clean build (0 warnings), CTest 1/1, mock suite 29/29, byte-level init checks for
  FT232H/FT2232D paths, autodetect checks for FT4232H (4-channel), FT233HP,
  FT232R. NOT yet tested against the new chips on real hardware.

## 1.0.0 — 2026-07-05 (MAJOR, first stable release)

- Renamed ftflash → ftdude; SPI-ISP (MPSSE / FT232R sync-bitbang / FT4222)
  plus LGT8F328P SWD transports; ~199-part catalogue; avrdude-style `-U`;
  unit + hardware test suites; MIT licence.
