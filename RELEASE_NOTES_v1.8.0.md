# ftdude 1.8.0

First public update since 1.0.0. Same deliberate scope — **FTDI + LGT, ISP + SWD** —
with much wider chip coverage, new input/output formats, a status-LED feature and
greatly expanded documentation. No breaking changes to the 1.0.0 CLI.

The full history — every release from 1.0.0 to 1.8.0, including the twelve
1.8.0-alpha pre-releases — is in [`CHANGELOG.md`](CHANGELOG.md).

## Highlights since 1.0.0

**More chips & transports**
- Autodetect + `-c` for FT4232H/HA (channel B via `-P`), the USB-PD **HP series**
  (FT232HP / 233HP / 2232HP / 2233HP / 4232HP / 4233HP), FT2232HA and FT2232C/D;
  FT245R/RN and FT232RN. New aliases `-c ft4232`, `-c ft2232d`, `-c ft245r`.
- **`-c lgtfast`** — LGT-SWD writes unchanged, but flash read via the MPSSE shift
  engine → verify runs several times faster.

**Input / output formats**
- **Motorola S-record** read/write and **ELF** input (auto-detected), alongside the
  existing Intel-HEX and raw binary.
- **`--json`** — machine-readable NDJSON on stdout (human log stays on stderr), for
  scripts and GUIs. Plus **`--version`**.

**Status LED**
- **`--led <pin>`** drives a spare pin as a progress LED on every transport —
  MPSSE low byte (AD4–7) and high byte (AC0–7), FT232R sync-bitbang (D4–7), FT4222
  GPIO.
- **Phase-specific patterns** — erase / write / verify / read are distinguishable
  at a glance, with an error latch.

**LGT ID / config**
- **`--id`** on the `lgt*` transports reports the **SWDID**, lock state and 32-bit
  **GUID** non-destructively. An honest **`--crack`** re-enables flash read by
  sacrificing the first 1 KB — the LGT re-locks on every reset, so there is no
  non-destructive flash read on this chip.

**Diagnostics**
- **Multi-level verbosity**: `-v` protocol debug, `-vv` / `--trace` raw transport
  byte trace, per transport.

**Documentation**
- Full eval-board **header maps** (FT2232H / FT4232H Mini Modules, UMFT4222EV,
  UM232R) and **schematic pinouts** (6-pin ICSP header, Arduino Nano, LGT8F328P
  boards).
- Bare-chip pinout tables, an SWD pin-mapping table for all three `lgt*` routes, a
  "Verbosity and tracing" section, and a much larger, task-grouped **Examples**
  section covering every command.

## Notes
- An experimental FT232R **CBUS** LED (`--led c0-c3`) was trialled in the alpha
  series and **removed** before release: CBUS bit-bang (0x20) and the sync-bitbang
  ISP mode (0x04) are mutually exclusive on the FT232R, so it cannot coexist with
  programming (bench-confirmed). Use `d4-d7` on the FT232R.
- Scope is unchanged — not a full avrdude replacement (no UPDI/PDI/TPI, non-FTDI
  programmers, terminal mode or `avrdude.conf`). See the README.

## Build
CMake ≥ 3.15, C11, the FTDI **D2XX** and **LibFT4222** SDKs placed next to the
sources. Platform commands are in the README.
