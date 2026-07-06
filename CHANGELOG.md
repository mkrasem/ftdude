# Changelog — ftdude

Versioning: [SemVer 2.0.0]. The API surface covers the CLI (flags, `-c` names,
output formats), the supported-hardware matrix, and the wiring contracts
documented in the README.

[SemVer 2.0.0]: https://semver.org/spec/v2.0.0.html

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
