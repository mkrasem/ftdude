# ftdude — Hardware-Testsuite (ATmega328P / Arduino Nano @ C232HD)

Zwei inhaltsgleiche Runner (**29 Checks**): `hw_test.py` (Python, plattformunabhängig) und
`hw_test.ps1` (PowerShell 7). Beide prüfen **alle** ftdude-Funktionen an echter Hardware und
stellen den Chip danach automatisch wieder her. Gedacht für einen
**Test-Nano** am C232HD. Läuft unter Windows, Linux und macOS (nur Python 3.7+
nötig, keine Zusatzpakete).

## Verkabelung (C232HD → Nano-ICSP, 3,3 V)

| C232HD-Ader | Signal | ICSP-Pin |
|-------------|--------|----------|
| orange  | SCK   | 3 |
| gelb    | MOSI  | 4 |
| grün    | MISO  | 1 |
| braun   | RESET | 5 |
| rot     | VCC   | 2 |
| schwarz | GND   | 6 |

(Rot ist beim C232HD-DDHSP-0 5 V VBUS — bei 3,3-V-only-Target extern versorgen.)

## Aufruf

```
# aus test/hardware/ heraus, ftdude-Pfad anpassen:
python hw_test.py --ftdude ..\..\build\Debug\ftdude.exe        # Python, Windows
python3 hw_test.py --ftdude ../../build/Debug/ftdude           # Python, Linux/macOS
.\hw_test.ps1 -Ftdude ..\..\build\Debug\ftdude.exe             # PowerShell 7 (Windows)
```

Parameter identisch; PowerShell nutzt die uebliche Schreibweise (`-Ftdude`, `-Sck`, `-NoRestore`, `-SkipFuseWrite`, `-Yes`).

Parameter:

| Param | Default | Wirkung |
|-------|---------|---------|
| `--ftdude <pfad>` | `ftdude` | Pfad zur ftdude-Executable |
| `--prog <name>` | `c232hd` | `-c`; `""` = ftdude auto-detektieren lassen |
| `--sck <kHz>` | `1000` | SPI-Takt (Nano@16 MHz verträgt mehr, z.B. `--sck 2000`) |
| `--part <name>` | `m328p` | erwartetes Teil |
| `--no-restore` | — | Nano **nicht** zurücksetzen (Test-Blink bleibt drauf) |
| `--skip-fuse-write` | — | den echten EESAVE-Toggle überspringen (nur Dry-Run testen) |
| `--yes` | — | keine Rückfrage stellen |

## Sicherheit

- **Backup + Restore:** Vor den Schreibtests werden **Flash + EEPROM gesichert**
  (`backup_flash.hex`, `backup_eeprom.hex`) und am Ende automatisch
  zurückgeschrieben — auch bei Fehler oder Abbruch (via `finally`). Der Nano bleibt
  exakt wie vorgefunden, **inkl. Bootloader**.
- **Fuses:** Nur `EESAVE` wird testweise gesetzt und **sofort revertiert**
  (harmlos, reversibel). Riskante Bits (SPIEN, RSTDISBL, DWEN, CKSEL …) werden
  **nie** angefasst — `--fuses-set` prüft zusätzlich die Signatur.
- **`--no-restore`:** Dann bleibt das Blink-Programm auf dem Chip und der
  **Bootloader ist weg** → in der Arduino-IDE „Werkzeuge → Bootloader brennen".

Hinweis zu Pfaden: Die `-U`-Tests laufen mit **relativen** Pfaden aus dem
Testverzeichnis (der Runner wechselt selbst dorthin). Seit ftdude 1.0 sind auch
absolute Windows-Pfade (`C:\…`) im `-U`-String sicher; für File-Ops gibt es zusätzlich
die Convenience-Flags (`--flash`, `--flash-bin`, `--dump-bin`, …).

## Was getestet wird

- **Identität/Fuses:** `-U signature:r` = 1E 95 0F, `--id`, `--fuses` (Decode),
  `-U lfuse/hfuse/efuse:r` (Hexwert), **mehrere `-U`** in einem Aufruf.
- **Flash:** `--flash` (+Auto-Verify), `-U flash:v`, `--dump`/`--verify` Round-Trip,
  **Rohbinär** über `-U …:r` *und* die Convenience-Flags **`--flash-bin`/`--dump-bin`**
  (Byte-Vergleich), **`-D`** (kein Auto-Erase).
- **EEPROM:** `--eeprom` (+Verify), `--eeprom-verify`, **read-diff** (unverändert →
  „0 changed", 3 geänderte Bytes → „3 changed"), `--eeprom-dump` Round-Trip.
- **Fuses per Name:** `--fuses-set EESAVE=0 -n` (Dry-Run ändert nichts), dann echter
  Toggle `EESAVE=0` → Bit 3 gesetzt → `EESAVE=1` revertiert (== Original).
- **Flags:** `-q` (kein Banner), `-n` (Trockenlauf, schreibt nichts), `-B 500kHz`.
- **Sicherheit:** falsches `-p` wird mit „signature mismatch" abgelehnt, `-p ?`
  listet die Teile.

Der Runner wurde gegen ein Mock-ftdude validiert (29/29 PASS), das PASS/FAIL-,
Round-Trip- und read-diff-Erkennung bestätigt.

## Fixtures (`fixtures/`)

- `blink328.hex` / `.bin` — mit avr-gcc kompiliertes Blink (PB5 / D13), sichtbarer
  Beleg für korrektes Flashen. Quelle: `blink328.c`.
- `eeprom_test.hex` / `.bin` — 256-Byte-Muster.
- `eeprom_test2.hex` — dasselbe mit **3 geänderten Bytes** (für den read-diff-Test).

Blink regenerieren (falls gewünscht):
```
avr-gcc -mmcu=atmega328p -DF_CPU=16000000UL -Os blink328.c -o blink328.elf
avr-objcopy -O ihex   -R .eeprom blink328.elf blink328.hex
avr-objcopy -O binary -R .eeprom blink328.elf blink328.bin
```

## Exit-Code

`0` = alle Tests bestanden, `1` = mindestens ein Fehlschlag. Am Ende steht eine
`PASS / FAIL / SKIP`-Zusammenfassung.

## Mock-Modus (ohne Hardware)

`mock_ftdude.py` bildet einen ATmega328P hinter der ftdude-CLI nach (Flash,
EEPROM, Fuses, Signatur; Zustand in `/tmp/mock_chip_state.json`). Damit lassen
sich Runner und CLI-Vertrag ganz ohne FTDI-Gerät prüfen:

```
python3 hw_test.py --ftdude ./mock_ftdude.py --yes
```

`/tmp/mock_chip_state.json` löschen, um den Mock-Chip auf den Werkszustand
zurückzusetzen. Der Python-Runner erkennt `.py`-Ziele und startet sie über den
Python-Interpreter; für den Mock-Modus daher `hw_test.py` verwenden (der
PowerShell-Runner erwartet eine echte Executable).
