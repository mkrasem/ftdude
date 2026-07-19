# ftdude

*Ein Kommandozeilen-Flasher im avrdude-Stil für FTDI- und LGT-Programmer.*

![C11](https://img.shields.io/badge/C-11-00599C?logo=c&logoColor=white)
![CMake](https://img.shields.io/badge/CMake-3.15+-064F8C?logo=cmake&logoColor=white)
![Platform](https://img.shields.io/badge/platform-Windows%20|%20Linux%20|%20macOS-4c4c4c)
![Version](https://img.shields.io/badge/version-1.8.0-orange)
![Lizenz](https://img.shields.io/badge/Lizenz-MIT-blue)

[Über](#über-das-projekt) · [Erste Schritte](#erste-schritte) · [Verwendung](#verwendung) · [English](README.md)

## Inhaltsverzeichnis

- [Über das Projekt](#über-das-projekt) — [Gebaut mit](#gebaut-mit) · [Funktionen](#funktionen)
- [Erste Schritte](#erste-schritte) — [Voraussetzungen](#voraussetzungen) · [Bauen](#bauen)
- [Verwendung](#verwendung) — [Programmer](#programmer--c) · [Verkabelung](#verkabelung) · [Beispiele](#beispiele) · [Ausführlichkeit](#ausführlichkeit-und-tracing)
- [avrdude-Kompatibilität](#avrdude-kompatibilität)
- [Bekannte Einschränkungen](#bekannte-einschränkungen)
- [Tests](#tests)
- [Roadmap](#roadmap)
- [Mitmachen](#mitmachen)
- [Lizenz](#lizenz)
- [Danksagung](#danksagung)

## Über das Projekt

ftdude ist ein einzelnes, in sich geschlossenes Kommandozeilen-Werkzeug, das AVR-Mikrocontroller über **FTDI**-USB-Interface-Chips flasht (und den register-kompatiblen **LGT8F328P**), und dabei einen Teil der vertrauten **avrdude**-CLI spricht. Es fasst mehrere früher getrennte FTDI-Flash-Tools in einem Binary zusammen: `-c` wählt Programmer und Transport, `-p` den Chip, und `-U flash:…` / `-U eeprom:…` die Operation.

Anders als avrdude braucht ftdude **keine `avrdude.conf`** und keine externe Konfiguration — der Chip-Katalog und die Fuse-Tabellen sind eingebaut. Es deckt bewusst **FTDI und LGT** über **SPI-ISP und LGT-SWD** ab; es ist kein vollständiger avrdude-Ersatz (siehe [avrdude-Kompatibilität](#avrdude-kompatibilität)).

### Gebaut mit

- **C11** — keine Laufzeit-Abhängigkeiten außer den FTDI-Treibern
- **CMake** (>= 3.15) — Windows (MSVC), Linux, Raspberry Pi (aarch64)
- **FTDI D2XX** (`ftd2xx`) und **LibFT4222** — Hersteller-SDKs, neben die Quellen gelegt

### Funktionen

- Flash **schreiben / lesen / verifizieren** in Intel-HEX **und** rohem Binär
- **EEPROM** schreiben / lesen / verifizieren, mit Read-Diff (nur geänderte Bytes werden geschrieben)
- **Fuse** lesen plus **modellspezifische Dekodierung** für ~199 AVR-Typen; Fuse-Bits **über Namen** setzen (`--fuses-set EESAVE=0`)
- Signatur lesen, Chip-Erase, Trockenlauf (`-n`), still (`-q`), konfigurierbarer ISP-Takt (`-B`)
- Mehrere `-U`-Operationen pro Aufruf; saubere stdout/stderr-Trennung im avrdude-Stil
- **Auto-Erkennung**: ist genau ein FTDI angeschlossen, kann `-c` entfallen
- Sechs Transporte: MPSSE-SPI, FT232R-Sync-Bitbang und FT4222-Hardware-SPI (AVR-ISP); LGT-SWD über jeden davon

## Erste Schritte

### Voraussetzungen

- Ein FTDI-basiertes Interface: ein **FT232H-Kabel (z. B. C232HD)**, ein FT2232H / FT4232H(A), ein HP-Serien-Chip (FT2x3xHP / FT4x3xHP), ein FT2232D, ein FT232R(N) / FT245R(N) / UM232R oder ein UMFT4222EV-Board.
- Der FTDI-**D2XX**-Treiber und das **LibFT4222**-SDK.
- Eine C-Toolchain und **CMake >= 3.15**.

Die Hersteller-SDKs neben die Quellen legen (wie im `ft4222`-Referenz-Layout):

```
ft4222/libft4222.h   + ft4222/windows/dll/{amd64,x86}/...
ftd2xx/ftd2xx.h      + ftd2xx/win/{AMD64,x86}/...
```

Unter Linux / Raspberry Pi D2XX und LibFT4222 installieren (Header nach `/usr/local/include`, Bibliotheken nach `/usr/local/lib`).

### Bauen

```
cmake -S . -B build -A x64          # Windows (MSVC)
cmake --build build --config Debug
```

```
cmake -S . -B build                 # Linux / Raspberry Pi
cmake --build build
```

Das Executable landet in `build/Debug/ftdude.exe` (Windows) bzw. `build/ftdude` (Linux). Liegt das FTDI-SDK unter Linux woanders, `-DFT4222_ROOT=/pfad` setzen.

## Verwendung

```
ftdude [-c <prog>] -p <part> [--sck <kHz>] [-F] -U <mem>:<op>:<datei>[:<fmt>]
```

`-p` wählt den Chip (oder `-p ?` listet alle ~199; weglassen für Auto-Erkennung per Signatur). `<mem>` ist `flash | eeprom | lfuse | hfuse | efuse | lock | signature`, `<op>` ist `w | r | v`, und `<fmt>` ist `i` (Intel-HEX, Standard), `r` (rohes Binär), `h/d/b/o` (Fuse-/Signatur-Werte) oder `m` (immediate).

Komfort-Flags: `--flash` / `--verify` (Eingabe automatisch erkannt), `--dump` (Intel-HEX-Ausgabe), `--flash-bin` / `--dump-bin` (rohes Binär), `--flash-srec` / `--dump-srec` (Motorola-S-Record), `--flash-elf` (ELF, nur Eingabe), `--eeprom` / `--eeprom-verify` / `--eeprom-dump`, `--fuses`, `--fuses-set NAME=0|1 …`, `--id`, `--erase`. Dazu `-D` (kein Auto-Erase), `-n` (Trockenlauf), `-q` (still), `-B <takt>`. `--json` gibt maschinenlesbare NDJSON-Ergebnisse auf stdout aus (fuer Skripte/GUIs); das Menschen-Log bleibt auf stderr.

### Programmer (`-c`)

| `-c` | Transport |
|------|-----------|
| `mpsse` / `c232hd` / `ft2232` / `ft4232` / `ft2232d` | AVR-ISP über MPSSE-SPI (FT232H / FT2232H / FT4232H(A) / HP-Serie / FT2232D) |
| `bitbang` / `um232r` / `ft232r` / `ft245r` | AVR-ISP über Sync-Bitbang (FT232R/RN, FT245R/RN, UM232R) |
| `ft4222` | AVR-ISP über FT4222-Hardware-SPI |
| `lgt` / `c232hd_lgt` | LGT8F328P über SWD (MPSSE-GPIO) |
| `lgtfast` | LGT8F328P über SWD, MPSSE-Shift-Reads (schnelles Verify; **andere Verdrahtung**) |
| `lgt232r` | LGT8F328P über SWD auf FT232R-Sync-Bitbang |
| `lgt4222` | LGT8F328P über SWD auf FT4222-GPIO (Spielerei; sehr langsam) |

### Verkabelung

**C232HD-Kabel an AVR-ICSP (3,3 V):**

| C232HD-Ader | Signal | ICSP-Pin |
|-------------|--------|----------|
| orange | SCK | 3 |
| gelb | MOSI | 4 |
| grün | MISO | 1 |
| braun | RESET | 5 |
| rot | VCC | 2 |
| schwarz | GND | 6 |

Die rote Ader des Standard-C232HD-DDHSP-0 ist 5-V-VBUS; reine 3,3-V-Targets extern versorgen.

**Vollständige C232HD-Ader-↔-ADBUS-Zuordnung** (Pad-Nummern und Farben nach FTDI-Datenblatt FT_000430). Die UART-Namen sind die Pad-Bezeichnungen des Datenblatts; im MPSSE-Modus sind es schlichte ADBUS-Leitungen. Die I/O-Pins sind 3,3-V-Zellen, 5-V-tolerant.

| Pad | Farbe | UART-Name | ADBUS | `mpsse` ISP | `lgt` | `lgtfast` |
|---|---|---|---|---|---|---|
| 1 | rot | VCC | — | VCC | VCC | VCC |
| 2 | orange | TXD | AD0 | SCK | SWC | SWC |
| 3 | gelb | RXD | AD1 | MOSI | SWD | SWD (gebrückt) |
| 4 | grün | RTS# | AD2 | MISO | RSTN | SWD (gebrückt) |
| 5 | braun | CTS# | AD3 | RESET | frei | RSTN |
| 6 | grau | DTR# | AD4 | frei | frei | frei |
| 7 | lila | DSR# | AD5 | frei | frei | frei |
| 8 | weiß | DCD# | AD6 | frei | frei | frei |
| 9 | blau | RI# | AD7 | frei | frei | frei |
| 10 | schwarz | GND | — | GND | GND | GND |

Grau (DTR# / **AD4**) ist von jedem Transport ungenutzt — der natürliche Pin für eine Status-LED (siehe unten).

#### Status-LED (optional)

Das Standard-C232HD hat rote/grüne LEDs in der Steckerhaube, aber sie hängen an den TXLED#/RXLED#-Ausgängen des FT232H — das sind **UART-Modus-Aktivitätssignale**: sie pulsen nicht bei MPSSE-Verkehr (SPI/SWD) und liegen nicht auf den Litzen, können also das Flashen nicht anzeigen.

Für eine treibbare Statusanzeige eine LED (+ ~330 Ω nach GND) an eine freie ADBUS-Litze legen — **grau (DTR# / AD4)** ist bei jedem Transport frei. Weil AD4 im selben MPSSE-*Set-Data-Bits-Low-Byte*-Wort wie SCK/MOSI/SWD mitläuft, lässt es sich phasengenau schalten (z. B. Blinken beim Löschen, Dauerlicht beim Schreiben, Dauerlicht bei Verify-OK, schnelles Blinken bei Fehler) — mit exaktem Timing und ohne EEPROM-Änderung. Die Ausgangs-Treiberstärke ist per FT_PROG wählbar (4/8/12/16 mA, Standard 4 mA).

Löt-freie Plug-and-Play-Alternative: statt des Kabels ein **FT232H-/FT2232H-Breakout** verwenden. Dort sind die ACBUS-Pins (C0–C7) auf Stiftleisten herausgeführt und softwaretreibbar (FT232H-High-Byte per *Set Data Bits High Byte* bzw. der freie zweite Kanal beim FT2232H) — eine LED (oder eine vorhandene Onboard-User-LED) steckt direkt auf einen Header-Pin.

*(`--led <pin>` deckt seit 1.8.0-alpha.7 **alle Transporte** ab: `4-7` / `ad4-ad7` = MPSSE-ADBUS (Low-Byte), `ac0-ac7` = MPSSE-ACBUS per *Set Data Bits High Byte* (H-Serie; FT2232D nur AC0–3; auf FT4232H abgelehnt — kein High-Byte), `d4-d7` = FT232R-Sync-Bitbang, `g0-g3` = FT4222-GPIO (`ft4222`: g0–g2, GPIO3 ist RESET; `lgt4222`: nur g3). Unpassende Pin-Transport-Kombinationen brechen beim Öffnen mit klarer Meldung ab. Der Standard-Build bleibt byteidentisch, wenn `--led` fehlt.)*

**Status-LED-Optionen je Interface.** Die eingebauten TX/RX-LEDs sind auf jedem Gerät UART-only, aber jedes Interface bietet freie, softwaretreibbare Pins:

| Interface (Chip) | Transporte | Freie treibbare Pins | Getrieben über |
|---|---|---|---|
| FT232H (C232HD, Breakout) | `mpsse` `lgt` `lgtfast` | AD4–AD7, plus alle ACBUS AC0–AC7 | Set Data Bits Low / High Byte |
| FT2232H (Mini-Modul, Breakout) | `mpsse`/`ft2232` `lgt` `lgtfast` | AD4–7, AC0–7, **und der komplette zweite Kanal** | Low-/High-Byte; Kanal B separat |
| FT4232H / FT4232HA | `mpsse`/`ft4232` `lgt` `lgtfast` | AD4–7 des aktiven Kanals (kein High-Byte), + 3 weitere Kanäle | Low-Byte; andere Kanäle separat |
| FT2232D | `mpsse`/`ft2232d` (nur ISP) | AD4–7, AC0–3 (12-Bit-Port), + Kanal B | Low-Byte + 4-Bit-High-Byte |
| FT232R/RN, FT245R/RN, UM232R | `bitbang` `lgt232r` | D4–D7 (im Sync-Bitbang-Byte) | Richtungsmaske + Ausgabebyte |
| FT4222H (UMFT4222EV) | `ft4222` `lgt4222` | `ft4222`: g0–g2 (GPIO3 = RESET) · `lgt4222`: g3 | FT4222-GPIO-API (nicht MPSSE) |
| HP-Serie (232HP/233HP/2232HP/4232HP) | wie die Nicht-HP-Zwillinge | wie oben je Typ | wie oben |

Die H-Serie führt ACBUS über *Set Data Bits High Byte* (0x82) heraus; **FT4232H hat kein High-Byte je Kanal** (nur Low-Byte). Der **FT2232H ist am bequemsten** — ftdude treibt nur Kanal A, also sind die 16 Pins von Kanal B komplett frei für eine unabhängige LED. Der **FT4222H** ist der Sonderfall: kein MPSSE, eine LED läuft dort über die FT4222-GPIO-API auf eigenem Code-Pfad.

**Phasen-Muster** (seit 1.8.0-alpha.8): Während Flash-/EEPROM-Operationen zeigt die LED die Phase über den `set_led`-Hook der Flash-Schicht an — Dauerlicht beim Löschen, ein Umschalten je Page beim Schreiben, halbe Rate beim Verifizieren, viertel Rate beim Lesen. Ein erfolgreicher Lauf endet mit dunkler LED; ein Verify-Fehler rastet sie bis zum Ende des Laufs ein. Außerhalb dieser Operationen (z. B. `--id`) bleibt der Aktivitäts-Heartbeat aus alpha.1, dezimiert auf Bussen, wo ein Umschalten ein eigenes Kommando kostet (ACBUS 1/8, FT4222-GPIO 1/32). Löschen, Schreiben und Verifizieren sind damit auf der Werkbank auf einen Blick unterscheidbar.

**CBUS am FT232R — in 1.8.0-alpha.12 entfernt.** alpha.9 bot `--led c0-c3`, um die Onboard-TX/RX-LEDs des FT232R (an CBUS0/CBUS1) per CBUS-Bitbang (`FT_SetBitMode`, Modus 0x20) ohne Löten anzusteuern. Der Praxistest hat es kassiert: Der FT232R hält immer nur einen Bit-Modus, und CBUS-Bitbang (0x20) schließt sich mit dem Sync-Bitbang-Modus (0x04) aus, der das ISP trägt. Der Wechsel auf CBUS zum LED-Update kappt die Sync-Bitbang-Engine — und RESET gleich mit —, sodass Programming-Enter/Verify beim ersten LED-Write scheitert (lauter Null-Reads, kein 0x53-Echo). Das ist eine FT232R-Architekturgrenze, kein Tuning-Problem; daher wurde die Pin-Angabe entfernt, und `--led c0-c3` verweist beim Aufruf jetzt in einer Zeile auf diese Notiz. Nutze stattdessen `d4-d7` (freier Pin im Sync-Bitbang-Byte, im selben Datenstrom mitgetrieben — dieser Weg ist praxiserprobt). Eine lötfreie Onboard-LED gibt es nur auf den FT2232H-/Breakout-Boards, wo die LED an einem ACBUS- oder Zweitkanal-Pin sitzt, der über MPSSE im selben Datenstrom erreichbar ist.

#### Andere Transporte

- **`bitbang` — FT232R / UM232R an AVR-ICSP:** TXD(D0)=SCK->3, RXD(D1)=MOSI->4, RTS#(D2)=MISO->1, CTS#(D3)=RESET->5, VIO->2 (VCC), GND->6. FT232R-Bitbang erreicht maximal rund 0,5–1 MHz SCK.
- **`ft4222` — UMFT4222EV (Mode 0) an AVR-ICSP, 3,3 V:** JP5.9=SCK->3, JP5.7=MOSI->4, JP5.8=MISO->1, JP4.7=GPIO3=RESET->5, JP5.2=VOUT3V3->2 (VCC), JP4.3=GND->6. Jumper JP8 1-2 für 3,3-V-I/O setzen.
- **`lgt` — C232HD an LGT8F328P (SWD):** orange=SWC, gelb=SWD (bidirektional), grün=RSTN, rot=VCC, schwarz=GND.
- **`lgtfast` — C232HD an LGT8F328P (SWD), schnelles Verify:** orange=SWC, **gelb _und_ grün beide an SWD** (gebrückt, kein Widerstand), braun=RSTN, rot=VCC, schwarz=GND. Der MPSSE-Shift-In tastet ADBUS2, daher muss SWD an ADBUS1 (Treiber) *und* ADBUS2 (Sense); RESET wandert deshalb auf ADBUS3.

#### Pinbelegung nackter Chips

Die Rollenzuordnung ist immer gleich: MPSSE nutzt xDBUS0=SCK, xDBUS1=MOSI, xDBUS2=MISO, xDBUS3=RESET; Sync-Bitbang nutzt D0=SCK, D1=MOSI, D2=MISO, D3=RESET. Physische IC-Pins je Gehäuse:

| Chip (Gehäuse) | SCK | MOSI | MISO | RESET |
|---|---|---|---|---|
| FT232H (48 LQFP/QFN) | 13 | 14 | 15 | 16 |
| FT2232H (64) — Kanal A / B | 16 / 38 | 17 / 39 | 18 / 40 | 19 / 41 |
| FT4232H·HA (64) — A / B | 16 / 26 | 17 / 27 | 18 / 28 | 19 / 29 |
| FT4232H-56Q — A / B | 12 / 22 | 13 / 23 | 14 / 24 | 15 / 25 |
| FT2232D (48 LQFP) — Kanal A | **24** | **23** | **22** | **21** |
| FT233HP (64 LQFP/QFN) | 28 | 29 | 30 | 31 |
| FT232HP (56 QFN) | 23 | 24 | 25 | 26 |

| Chip (SSOP-28) | SCK (D0) | MOSI (D1) | MISO (D2) | RESET (D3) |
|---|---|---|---|---|
| FT232R / FT232RN | TXD = 1 | RXD = 5 | RTS# = 3 | CTS# = 11 |
| FT245R / FT245RN | D0 = 1 | D1 = 5 | D2 = 3 | D3 = 11 |

> **FT2232D-Falle:** Die ADBUS-Pinreihenfolge läuft *rückwärts* (24→21) gegenüber dem FT2232H (16→19). Wer nach H-Serien-Muskelgedächtnis verdrahtet, vertauscht SCK und RESET. (FT232RN im QFN-32: TXD=30, RXD=2, RTS#=32, CTS#=8.)

**FT4222H (QFN-32, Chip-Modus 0)** — der `ft4222`-Transport nutzt den SPI-Master plus GPIO3:

| Rolle | Signal | IC-Pin | UMFT4222EV |
|---|---|---|---|
| SCK | SCK | 8 | JP5.9 |
| MOSI | MOSI | 10 | JP5.7 |
| MISO | MISO | 9 | JP5.8 |
| RESET | GPIO3 | 16 | JP4.7 |

#### Modul- und Eval-Board-Header

Vollständige Header-Karten für die vier Boards, die diesem Projekt am häufigsten begegnen — im selben Spaltenschema wie die C232HD-Tabelle oben: eine Rollenspalte je Transport, verifiziert gegen die FTDI-Board-Datenblätter (Dokumentnummern in der Quellenzeile). Jeder Stecker-Pin ist einzeln unter seiner realen Bezeichnung geführt (CN2-7, CN3-9, JP5-1 …); die Zeilen folgen der Pin-Reihenfolge des Steckers, sodass die verwürfelten Läufe (AC1 vor AC0, BD1 vor BD0) sichtbar sind. »frei« = der Transport könnte den Pin treiben, nutzt ihn aber nicht; »—« = Versorgungs-, Status- oder Fremdkanal-Pin außerhalb der Transport-Reichweite. Alle möglichen Kanäle sind aufgeführt.

**FT2232H-Mini-Modul.** Zwei MPSSE-Kanäle: Kanal A auf CN2, Kanal B auf CN3 — beide können ISP/SWD. Per Default öffnet ftdude Kanal A; Kanal B wählst du über dessen Geräteindex mit `-P`. Bus-Power braucht zwei Brücken: VBUS→VCC (CN3-1 an CN3-3) und V3V3→VIO (CN2-1/3/5 an CN2-11, CN2-21, CN3-12, CN3-22).

**CN2 — Kanal A (ADBUS + ACBUS):**

| CN-Pin | Signal | mpsse ISP | lgt | lgtfast |
|---|---|---|---|---|
| CN2-1 | V3V3 | 3V3 | 3V3 | 3V3 |
| CN2-2 | GND | GND | GND | GND |
| CN2-3 | V3V3 | 3V3 | 3V3 | 3V3 |
| CN2-4 | GND | GND | GND | GND |
| CN2-5 | V3V3 | 3V3 | 3V3 | 3V3 |
| CN2-6 | GND | GND | GND | GND |
| CN2-7 | AD0 | SCK | SWC | SWC |
| CN2-8 | RESET# | — | — | — |
| CN2-9 | AD2 | MISO | RSTN | SWD (gebr.) |
| CN2-10 | AD1 | MOSI | SWD | SWD (gebr.) |
| CN2-11 | VIO | VIO | VIO | VIO |
| CN2-12 | AD3 | RESET | frei | RSTN |
| CN2-13 | AD5 | frei | frei | frei |
| CN2-14 | AD4 | frei | frei | frei |
| CN2-15 | AD7 | frei | frei | frei |
| CN2-16 | AD6 | frei | frei | frei |
| CN2-17 | AC1 | frei | frei | frei |
| CN2-18 | AC0 | frei | frei | frei |
| CN2-19 | AC3 | frei | frei | frei |
| CN2-20 | AC2 | frei | frei | frei |
| CN2-21 | VIO | VIO | VIO | VIO |
| CN2-22 | AC4 | frei | frei | frei |
| CN2-23 | AC6 | frei | frei | frei |
| CN2-24 | AC5 | frei | frei | frei |
| CN2-25 | SUSPEND# | — | — | — |
| CN2-26 | AC7 | frei | frei | frei |

AD4–AD7 sind die `--led 4-7`-Pins, AC0–AC7 die `--led ac0-ac7`-Pins. `RESET#` (CN2-8) setzt den FT2232H selbst zurück — **nicht** das Target-RESET; `SUSPEND#` ist ein Statusausgang.

**CN3 — Kanal B (BDBUS + BCBUS, Versorgung, EEPROM):**

| CN-Pin | Signal | mpsse ISP | lgt | lgtfast |
|---|---|---|---|---|
| CN3-1 | VBUS | — | — | — |
| CN3-2 | GND | GND | GND | GND |
| CN3-3 | VCC | — | — | — |
| CN3-4 | GND | GND | GND | GND |
| CN3-5 | CS | — | — | — |
| CN3-6 | CLK | — | — | — |
| CN3-7 | DATA | — | — | — |
| CN3-8 | PWREN# | — | — | — |
| CN3-9 | BC7 | frei | frei | frei |
| CN3-10 | BC6 | frei | frei | frei |
| CN3-11 | BC5 | frei | frei | frei |
| CN3-12 | VIO | VIO | VIO | VIO |
| CN3-13 | BC4 | frei | frei | frei |
| CN3-14 | BC3 | frei | frei | frei |
| CN3-15 | BC2 | frei | frei | frei |
| CN3-16 | BC1 | frei | frei | frei |
| CN3-17 | BC0 | frei | frei | frei |
| CN3-18 | BD7 | frei | frei | frei |
| CN3-19 | BD6 | frei | frei | frei |
| CN3-20 | BD5 | frei | frei | frei |
| CN3-21 | BD4 | frei | frei | frei |
| CN3-22 | VIO | VIO | VIO | VIO |
| CN3-23 | BD3 | RESET | frei | RSTN |
| CN3-24 | BD2 | MISO | RSTN | SWD (gebr.) |
| CN3-25 | BD1 | MOSI | SWD | SWD (gebr.) |
| CN3-26 | BD0 | SCK | SWC | SWC |

Die Kanal-B-Rollen gelten, sobald du Kanal B per `-P` öffnest; per Default (Kanal A aktiv) ist ganz CN3 frei — ideal für eine unabhängige LED. BD4–BD7 sind dann die `--led`-Pins des Low-Byte, BC0–BC7 die des High-Byte. CS/CLK/DATA gehören zum Konfigurations-EEPROM (unbeschaltet lassen).

**FT4232H-Mini-Modul.** Von den vier Kanälen können nur A und B MPSSE — und beide liegen auf CN2. Kanal A ist Default, Kanal B wählst du per `-P`; pro Lauf ist genau ein Kanal aktiv. Gleiche Bus-Power-Brücken wie beim FT2232H-Modul. Der Chip hat **kein** High-Byte — `--led ac*` wird beim Öffnen abgewiesen; die LED-Pins sind AD4–AD7 (Kanal A) bzw. BD4–BD7 (Kanal B).

**CN2 — Kanäle A und B (beide MPSSE-fähig):**

| CN-Pin | Signal | mpsse ISP | lgt | lgtfast |
|---|---|---|---|---|
| CN2-1 | V3V3 | 3V3 | 3V3 | 3V3 |
| CN2-2 | GND | GND | GND | GND |
| CN2-3 | V3V3 | 3V3 | 3V3 | 3V3 |
| CN2-4 | GND | GND | GND | GND |
| CN2-5 | V3V3 | 3V3 | 3V3 | 3V3 |
| CN2-6 | GND | GND | GND | GND |
| CN2-7 | AD0 (Kanal A) | SCK | SWC | SWC |
| CN2-8 | RESET# | — | — | — |
| CN2-9 | AD2 (Kanal A) | MISO | RSTN | SWD (gebr.) |
| CN2-10 | AD1 (Kanal A) | MOSI | SWD | SWD (gebr.) |
| CN2-11 | VIO | VIO | VIO | VIO |
| CN2-12 | AD3 (Kanal A) | RESET | frei | RSTN |
| CN2-13 | AD5 (Kanal A) | frei | frei | frei |
| CN2-14 | AD4 (Kanal A) | frei | frei | frei |
| CN2-15 | AD7 (Kanal A) | frei | frei | frei |
| CN2-16 | AD6 (Kanal A) | frei | frei | frei |
| CN2-17 | BD1 (Kanal B) | MOSI | SWD | SWD (gebr.) |
| CN2-18 | BD0 (Kanal B) | SCK | SWC | SWC |
| CN2-19 | BD3 (Kanal B) | RESET | frei | RSTN |
| CN2-20 | BD2 (Kanal B) | MISO | RSTN | SWD (gebr.) |
| CN2-21 | VIO | VIO | VIO | VIO |
| CN2-22 | BD4 (Kanal B) | frei | frei | frei |
| CN2-23 | BD6 (Kanal B) | frei | frei | frei |
| CN2-24 | BD5 (Kanal B) | frei | frei | frei |
| CN2-25 | SUSPEND# | — | — | — |
| CN2-26 | BD7 (Kanal B) | frei | frei | frei |

Die `mpsse`-Spalte gilt auch für `ft4232`. `RESET#` (CN2-8) ist der Chip-Reset, nicht das Target-RESET.

**CN3 — Kanäle C und D (nur UART/Bitbang):**

| CN-Pin | Signal | mpsse ISP | lgt | lgtfast |
|---|---|---|---|---|
| CN3-1 | VBUS | — | — | — |
| CN3-2 | GND | GND | GND | GND |
| CN3-3 | VCC | — | — | — |
| CN3-4 | GND | GND | GND | GND |
| CN3-5 | CS | — | — | — |
| CN3-6 | CLK | — | — | — |
| CN3-7 | DATA | — | — | — |
| CN3-8 | PWREN# | — | — | — |
| CN3-9 | DD7 | — | — | — |
| CN3-10 | DD6 | — | — | — |
| CN3-11 | DD5 | — | — | — |
| CN3-12 | VIO | VIO | VIO | VIO |
| CN3-13 | DD4 | — | — | — |
| CN3-14 | DD3 | — | — | — |
| CN3-15 | DD2 | — | — | — |
| CN3-16 | DD1 | — | — | — |
| CN3-17 | DD0 | — | — | — |
| CN3-18 | CD7 | — | — | — |
| CN3-19 | CD6 | — | — | — |
| CN3-20 | CD5 | — | — | — |
| CN3-21 | CD4 | — | — | — |
| CN3-22 | VIO | VIO | VIO | VIO |
| CN3-23 | CD3 | — | — | — |
| CN3-24 | CD2 | — | — | — |
| CN3-25 | CD1 | — | — | — |
| CN3-26 | CD0 | — | — | — |

Kanäle C und D können kein MPSSE — für ftdudes Transporte also außer Reichweite (»—«). Als GPIO für andere Tools sind sie natürlich nutzbar.

**UMFT4222EV.** Mode 0 für ftdude: JP2 und JP3 je in Stellung 2-3 (DCNF0 = DCNF1 = 0). Bus-Power: JP9 gesteckt (Default); 3,3-V-I/O: JP8 gesteckt (VOUT3V3→VCCIO).

**JP5 — SPI-Seite:**

| JP-Pin | Signal | ft4222 ISP | lgt4222 |
|---|---|---|---|
| JP5-1 | VCCIO | VCCIO | VCCIO |
| JP5-2 | VOUT3V3 | VCC | VCC |
| JP5-3 | GND | GND | GND |
| JP5-4 | IO3 | frei | frei |
| JP5-5 | IO2 | frei | frei |
| JP5-6 | GND | GND | GND |
| JP5-7 | MOSI | MOSI | frei |
| JP5-8 | MISO | MISO | frei |
| JP5-9 | SCK | SCK | frei |
| JP5-10 | GND | GND | GND |
| JP5-11 | RESET# | — | — |
| JP5-12 | GND | GND | GND |

**JP4 — GPIO-Seite:**

| JP-Pin | Signal | ft4222 ISP | lgt4222 |
|---|---|---|---|
| JP4-1 | VBUS | — | — |
| JP4-2 | VCCIN | — | — |
| JP4-3 | GND | GND | GND |
| JP4-4 | GPIO0 | frei | SWC |
| JP4-5 | GPIO1 | frei | SWD |
| JP4-6 | GPIO2 | frei | RSTN |
| JP4-7 | GPIO3 | RESET | frei |
| JP4-8 | GND | GND | GND |
| JP4-9 | SS0O | — | — |
| JP4-10 | BCD_DET | frei | frei |
| JP4-11 | SS | — | — |
| JP4-12 | GND | GND | GND |

`ft4222`-LED-Pins: `--led g0-g2` (GPIO0–GPIO2); `lgt4222`: `--led g3` (GPIO3). GPIO2 ist ab Werk SUSP_OUT und wird beim Öffnen freigegeben. VOUT3V3 liefert insgesamt ≤ 100 mA; `RESET#` (JP5-11) ist der Chip-Reset, nicht das Target-RESET. SS0O ist der Hardware-Chipselect (ungenutzt); SS im Master-Betrieb laut Datenblatt auf High legen.

**UM232R (24-Pin-DIP).** J2 gesteckt = Bus-Power (Default); J1 in Stellung 1-2 = 3,3-V-I/O.

| DIP-Pin | Signal | bitbang ISP | lgt232r |
|---|---|---|---|
| 1 | TXD = D0 | SCK | SWC |
| 2 | DTR# = D4 | frei | frei |
| 3 | RTS# = D2 | MISO | frei |
| 4 | VIO | VIO | VIO |
| 5 | RXD = D1 | MOSI | SWD |
| 6 | RI# = D7 | frei | frei |
| 7 | GND | GND | GND |
| 8 | DSR# = D5 | frei | frei |
| 9 | DCD# = D6 | frei | frei |
| 10 | CTS# = D3 | RESET | RSTN |
| 11 | CB4 | — | — |
| 12 | CB2 | — | — |
| 13 | SLD | — | — |
| 14 | USB | — | — |
| 15 | VCC | — | — |
| 16 | PU2 | — | — |
| 17 | PU1 | — | — |
| 18 | CB3 | — | — |
| 19 | 3V3 | 3V3 | 3V3 |
| 20 | RST# | — | — |
| 21 | VCC | — | — |
| 22 | CB1 | — | — |
| 23 | CB0 | — | — |
| 24 | GND | GND | GND |

D4–D7 sind die `--led d4-d7`-Pins. Die CBUS-Pins (CB0–CB4) liegen auf den DIP-Pins, aber ftdude kann sie nicht treiben — `--led c0-c3` wurde in alpha.12 entfernt (siehe Status-LED-Abschnitt); Onboard-LEDs hat das UM232R ohnehin keine. VIO setzt den I/O-Pegel (J1 1-2 = 3,3 V) und dient zugleich als Target-VCC-Abgriff; `RST#` ist der Chip-Reset, nicht das Target-RESET; PU1/PU2 nur für Self-Power; 3V3 liefert ≤ 50 mA.

#### Schematische Pinouts (Pin-Lage)

Die Tabellen oben sagen *welcher* Pin was ist; diese Skizzen zeigen, *wo* er sitzt. Die FTDI-Seite der Verdrahtung steht in der C232HD-Tabelle bzw. den Header-Karten oben, hier die Target-Seite.

**AVR-ICSP und Arduino Nano** (Transporte `mpsse` / `bitbang`):

```
   AVR 6-pin ISP (2x3, 2.54 mm) -- Draufsicht, Pin 1 = quadratisches Pad

        +---------+
   MISO |  1   2  | VCC
    SCK |  3   4  | MOSI
   RST# |  5   6  | GND
        +---------+
```

```
   Arduino Nano (ATmega328P) -- SCK/MISO/MOSI und der Onboard-ICSP

   Digital-Seite          Onboard-6-Pin-ICSP (Ende gegenueber USB)
    D13 = SCK                 +---------+
    D12 = MISO           MISO |  1   2  | VCC (+5V)
    D11 = MOSI            SCK |  3   4  | MOSI
    RST = RESET          RST# |  5   6  | GND
    5V / GND                  +---------+
```

**LGT8F328P-Board** (Transporte `lgt` / `lgt232r` / `lgt4222`):

```
   LGT8F328P "Nano-style" (LQFP32 MiniEVB) -- Programmierung ueber SWC/SWD, NICHT ueber ISP

   Lange Seiten wie beim Arduino Nano; SWC + SWD sind Zusatz-
   Pins, meist als kleine Gruppe an einem Ende (der Aufdruck variiert je Hersteller):

        +----------------------+
        | ...   D13   GND  ... |
        |                      |
        |     [SWC] [SWD]      |   <- Zusatz-Pins (teils 4-polig mit VCC/GND)
        +----------------------+

   ftdude-SWD-Verdrahtung (lgt / lgt232r / lgt4222):
      SWC   ->  Board-SWC
      SWD   ->  Board-SWD   (bidirektional)
      RSTN  ->  Board-RST
      VCC   ->  Board-5V / VCC     GND  ->  Board-GND
```

Die genaue Lage von SWC/SWD unterscheidet sich zwischen Herstellern (Nano-, UNO-, Pro-Mini-, Micro-Zuschnitt) — vor dem Anklemmen den Aufdruck prüfen. Die UNO-artigen AZ-Delivery-Boards führen SWC/SWD teils gar nicht heraus.

#### SWD-Pinbelegung (LGT8F328P)

Die drei `lgt*`-Routen verwenden feste Leitungen (definiert am Kopf der jeweiligen Transport-Quelldatei):

| Route | SWC | SWD (bidirektional) | RSTN |
|---|---|---|---|
| `lgt` (MPSSE, nur H-Serie) | ADBUS0 | ADBUS1 | ADBUS2 |
| `lgtfast` (MPSSE, nur H-Serie) | ADBUS0 | ADBUS1 **+** ADBUS2 (gebrückt) | ADBUS3 |
| `lgt232r` (FT232R/RN) | D0 = TXD (SSOP-Pin 1, UM232R-Pin 1) | D1 = RXD (SSOP-Pin 5, UM232R-Pin 5) | D3 = CTS# (SSOP-Pin 11, UM232R-Pin 10) |
| `lgt4222` (FT4222H) | GPIO0 = Pin 13 (JP4.4) | GPIO1 = Pin 14 (JP4.5) | GPIO2 = Pin 15 (JP4.6) |

`lgtfast` ist dasselbe Protokoll wie `lgt`, liest den Flash aber über die MPSSE-Shift-Engine (ein Kommando je Byte statt ein GPIO-Read je Bit) — das Verify läuft mehrfach schneller. Der Shift-In tastet TDI (ADBUS2); deshalb ist SWD über ADBUS1+ADBUS2 gebrückt und RESET liegt auf ADBUS3 — eine kleine Umverdrahtung gegenüber `lgt`. Das Schreiben bleibt GPIO-Bitbang und unverändert. Neu in 1.7.0; vor produktivem Einsatz ein bekanntes Image gegenprüfen. Am besten über einen USB-Hub (direkte Laptop-Ports können die hochohmigen Lese-Fenster stören).

Für nackte H-Serien-Chips gelten die ersten drei Signalspalten der MPSSE-Tabelle oben (SCK-Spalte = SWC, MOSI-Spalte = SWD, MISO-Spalte = RSTN); ADBUS3 bleibt frei. LGT-SWD läuft nur auf der H-Serie, nicht auf dem FT2232D. GPIO2 des FT4222H ist ab Werk als SUSP_OUT belegt — ftdude gibt den Pin beim Öffnen per `SetSuspendOut` frei.

Header-Karten für die FT2232H-/FT4232H-Mini-Module, das UMFT4222EV und das UM232R stehen oben; andere Breakouts beschriften ihre Header mit den xDBUS-Signalnamen — dort genügt die Rollentabelle. Die IC-Pinnummern von FT4233HP/FT4232HP und FT2233HP/FT2232HP wurden hier nicht gegengeprüft — siehe DS_FT4233HP / DS_FT2233HP, Abschnitt 3.4. Quellen: DS_FT232H, DS_FT2232H, DS_FT4232H (FT_000060), DS_FT2232D, FT233HP/FT232HP-Datenblatt (FT_001484), DS_FT232RN, DS_FT245R(N), DS_FT4222H, AN_184 (FT_000507), DS_UMFT4222EV (FT_001057), DS_FT2232H_Mini_Module (FT_000114), DS_FT4232H_Mini_Module (FT_000115), DS_UM232R (FT_000051).

Die Pin-Bit-Zuordnungen stehen jeweils am Kopf der Transport-Quelldatei und lassen sich leicht ändern.

### Beispiele

Alle Beispiele nutzen `-p m328p` (ATmega328P) — setze dein Teil ein (`ftdude -p ?` listet ~199). `-c` ist optional, wenn genau ein FTDI steckt; sonst einen Transport wählen (`ftdude -c ?`).

**Flashen, verifizieren, lesen.**

```
# FTDI automatisch erkennen, flashen und verifizieren (Eingabe Intel-HEX; Verify implizit)
ftdude -p m328p --flash blink.hex

# Expliziter Programmer + ISP-Takt (-B ist ein Alias für --sck)
ftdude -c c232hd -p m328p --sck 1MHz --flash blink.hex

# Nur verifizieren (kein Schreiben); Flash als Intel-HEX auslesen
ftdude -c c232hd -p m328p --verify blink.hex
ftdude -c c232hd -p m328p --dump   backup.hex

# Auto-Verify überspringen; vorhandenen Flash behalten (kein Auto-Chip-Erase, avrdude -D)
ftdude -c c232hd -p m328p --flash blink.hex --no-verify
ftdude -c c232hd -p m328p -D --flash patch.hex

# Fortschrittsbalken; still (nur Fehler); Trockenlauf (schreibt nichts)
ftdude -c c232hd -p m328p --flash blink.hex --progress
ftdude -c c232hd -p m328p --flash blink.hex -q
ftdude -c c232hd -p m328p -n --flash blink.hex
```

**Dateiformate** (`a` = Auto-Erkennung bei Eingabe, Default; Ausgabe standardmäßig Intel-HEX).

```
# Rohbinär rein / raus
ftdude -c c232hd -p m328p --flash-bin firmware.bin
ftdude -c c232hd -p m328p --dump-bin  backup.bin

# Motorola-S-Record rein / raus
ftdude -c c232hd -p m328p --flash-srec firmware.srec
ftdude -c c232hd -p m328p --dump-srec  backup.srec

# ELF direkt aus avr-gcc (nur Eingabe) — automatisch erkannt oder erzwungen
ftdude -c c232hd -p m328p --flash     firmware.elf
ftdude -c c232hd -p m328p --flash-elf firmware.elf

# Gleiche Operationen, avrdude-Stil -U mit explizitem Formatfeld
ftdude -c c232hd -p m328p -U flash:w:firmware.bin:r     # Rohbinär schreiben
ftdude -c c232hd -p m328p -U flash:v:blink.hex:i        # Intel-HEX verifizieren
ftdude -c c232hd -p m328p -U flash:r:backup.srec:s      # lesen -> S-Record
```

**Fuses** (nur AVR).

```
# lfuse / hfuse / efuse / lock lesen
ftdude -c c232hd -p m328p --fuses

# Eine Fuse per Wert schreiben (dediziertes Flag oder -U mit Immediate m)
ftdude -c c232hd -p m328p --lfuse 0xE2
ftdude -c c232hd -p m328p -U hfuse:w:0xD9:m

# Eine Fuse auf stdout lesen (hex); Bits per Name setzen (sicherer als Rohwerte)
ftdude -c c232hd -p m328p -U hfuse:r:-:h
ftdude -c c232hd -p m328p --fuses-set EESAVE=0 SPIEN=0
```

**EEPROM** (nur AVR-ISP — der LGT emuliert EEPROM im Flash).

```
# Schreiben (Auto-Verify, kein Chip-Erase), lesen, verifizieren
ftdude -c c232hd -p m328p --eeprom        data.eep
ftdude -c c232hd -p m328p --eeprom-dump   eeprom.hex
ftdude -c c232hd -p m328p --eeprom-verify data.eep

# Flash und EEPROM in einem Lauf (in Reihenfolge ausgeführt)
ftdude -c c232hd -p m328p --flash fw.hex --eeprom data.eep
```

**Signatur, Löschen, Auflistungen.**

```
ftdude -c c232hd -p m328p --id                 # Signatur lesen + melden
ftdude -c c232hd -p m328p --erase              # nur Chip-Erase
ftdude -c c232hd -p m328p -U signature:r:-:h   # Signatur -> stdout (hex)
ftdude -p ?                                     # ~199 Teile auflisten
ftdude -c ?                                     # alle Programmer auflisten
ftdude --version
```

**Status-LED** — ein freier Pin signalisiert die Phase beim Flashen/Lesen/Verifizieren (Verdrahtung siehe [Status-LED](#status-led-optional)). Der Bus hängt vom Chip ab:

```
ftdude -c c232hd  -p m328p --led ad4 --flash fw.hex   # MPSSE-ADBUS (FT232H/2232H)
ftdude -c c232hd  -p m328p --led ac0 --flash fw.hex   # MPSSE-High-Byte (nur H-Serie)
ftdude -c bitbang -p m328p --led d4  --flash fw.hex   # FT232R-Sync-Bitbang-Byte
ftdude -c ft4222  -p m328p --led g0  --flash fw.hex   # FT4222-GPIO
```

**Transport-/chip-spezifisch.**

```
# FT2232H / FT4232H: Kanal B über dessen Geräteindex wählen (Kanal A ist Default)
ftdude -c ft2232 -P 1 -p m328p --flash fw.hex        # Kanal B = BDBUS auf CN3
ftdude -c ft4232 -P 1 -p m328p --flash fw.hex        # Kanal B = BDBUS auf CN2

# FT2232C/D (12-MHz-MPSSE-Basistakt)
ftdude -c ft2232d -p m328p --id

# FT245R-Paralleladapter (SPI auf D0..D3 statt TXD/RXD/RTS/CTS)
ftdude -c ft245r -p m328p --flash fw.hex

# FT4222H-Hardware-SPI
ftdude -c ft4222 -p m328p --flash fw.hex

# Maschinenlesbares NDJSON auf stdout (Human-Log bleibt auf stderr) — für Skripte / GUIs
ftdude -c c232hd -p m328p --flash fw.hex --json
```

**LGT8F328P** (proprietäres Einleiter-SWD, *nicht* ARM-SWD).

```
ftdude -c lgt     -p m328p --flash fw.hex     # via MPSSE-GPIO (C232HD)
ftdude -c lgtfast -p m328p --flash fw.hex     # dito, MPSSE-Shift-Reads -> viel schnelleres Verify
ftdude -c lgt232r -p m328p --id               # via FT232R-Sync-Bitbang (Verify langsam)
ftdude -c lgt4222 -p m328p --id               # via FT4222-GPIO (sehr langsam -- Spielerei)

# Zerstörungsfrei: Signatur, SWDID, Lock-Status, GUID
ftdude -c lgt -p m328p --id

# Gesperrten Chip lesen: bricht den Leseschutz, LÖSCHT das erste 1 KB (0x000-0x3FF),
# rettet 0x400.. — zwei gleichwertige Schreibweisen:
ftdude -c lgt -p m328p --dump out.hex -F
ftdude -c lgt -p m328p --crack
```

**Debugging.**

```
ftdude -c mpsse -p m328p --id -v         # Protokoll-Diagnose (ISP-Connect, RD_DELAY)
ftdude -c mpsse -p m328p --id --trace    # + roher Transport-Byte-Trace (= -vv)
```

### Ausführlichkeit und Tracing

ftdude kennt drei Ausgabestufen:

| Stufe | Flags | Ausgabe |
|---|---|---|
| 0 | *(Standard)* | nur Status und Fehler |
| 1 | `-v` | Protokoll-Diagnose: ISP-Connect-Versuche, Bitbang-Lesephasen-Kalibrierung (`RD_DELAY`) |
| 2 | `-vv` / `--trace` | zusätzlich ein roher Byte-Trace jedes Transport-Transfers |

Mehrfaches `-v` addiert sich (`-v -v`, `-vvv`, `-vvvv` funktionieren alle; Stufen
über 2 verhalten sich derzeit wie 2), und `--trace` setzt schlicht
Stufe 2 — je nachdem, was sich besser liest.

Der Trace zeigt jedes Schreiben an (`>>`) und Lesen vom (`<<`) FTDI-Treiber,
je Transport gekennzeichnet (`mpsse`, `bitbang`, `ft4222`, `swd-mpsse`,
`swd-bitbang`). Kommentierter echter Mitschnitt von `--id` gegen einen
ATmega328P am FT232H:

```
[mpsse >>] aa                          MPSSE-Sync-Probe
[mpsse >>] 8a 97 8d 86 ef 00 80 08 0b  Takt-Init + Pin-Setup (ein FT2232D lässt 8a/97/8d weg)
[mpsse >>] 31 03 00 ac 53 00 00        4-Byte-SPI-Frame: AVR-ISP Programming Enable
[mpsse <<] ff ff 53 00                 Echo 53 in Byte 3 -> Target ist im ISP-Modus
[mpsse >>] 31 03 00 30 00 00 00        Signatur-Byte 0 lesen
[mpsse <<] 00 30 00 1e                 Antwort liefert den Wert im letzten Byte (1E)
```

Transfers über 32 Bytes werden mit Restzähler gekürzt (`... (+n)`);
`[ft4222 rs]`-Zeilen markieren `/RESET`-GPIO-Wechsel am FT4222; `lgt4222`
ist bewusst ohne Trace (einzelne GPIO-Zugriffe, kein Byte-Strom). Am nützlichsten
bei der Inbetriebnahme neuer Chips oder neuer Verkabelung: einen fehlschlagenden Trace mit
dem gesunden Mitschnitt oben vergleichen.

## avrdude-Kompatibilität

ftdude spricht die avrdude-CLI **für seinen Bereich** (klassische AVRs über ISP): `-c/-p/-P`, `-U mem:op:datei:fmt`, Formate `a`/`i`/`r`/`s`/`e`/`h`/`d`/`b`/`o`/`m`, `-e/-D/-n/-q/-F/-V/-v`, `-B` (ISP-Takt), mehrere `-U`, stdout/stderr-Trennung, `-p ?` / `-c ?`. `-b <baud>` wird angenommen und ignoriert.

**Das Eingabeformat wird automatisch aus dem Dateiinhalt erkannt:** die ELF-Signatur -> ELF, `:` -> Intel-HEX, `S`+Ziffer -> S-Record, sonst rohes Binaer. `--flash` / `--verify` und `-U ...:w`/`:v` nehmen also alle drei ohne Suffix; erzwingen mit `:i`/`:r`/`:s` (oder `--flash-bin` / `--flash-srec`). Die Ausgabe ist standardmaessig Intel-HEX.

**Bewusst außerhalb des Umfangs** (ftdude ist FTDI + LGT, ISP + SWD):

- Nicht-FTDI-Programmer (JTAG-ICE, PICkit / SNAP / Atmel-ICE, USBasp, serielles Arduino-as-ISP, ...)
- UPDI / PDI / TPI (AVR-0/1/2, Xmega, neuere ATtiny)
- Terminal-Modus (`-t`), Konfigdatei (`-C` / avrdude.conf), die avrdude-GUI
- Hochspannungs-Programmierung, `-x` hardwarespezifische Parameter

Deshalb funktioniert ftdude **nicht** als Drop-in hinter AVRDUDESS, das das echte avrdude mit `-C avrdude.conf` und avrdudes eigenen Programmer-IDs ansteuert.

## Bekannte Einschränkungen

- **Der LGT8F328P hat kein Standard-SPI-ISP** — seine native Schnittstelle ist SWD/SWC. Für LGT-Chips die `lgt*`-Transporte nutzen; die SPI-Transporte (`mpsse` / `bitbang` / `ft4222`) sind für echte AVRs.
- **Der LGT8F328P sperrt bei jedem Reset wieder zu — ein zerstörungsfreies Flash-Lesen gibt es nicht.** Eine frische SWD-Session sieht den Chip immer gesperrt (SWDID `0x3E`); das flüchtige `0x3F` existiert nur *innerhalb* einer Session nach dem Entsperren und überlebt weder Reset noch Power-Cycle (hardware-bestätigt). `--id` liest SWDID und GUID zerstörungsfrei. Den Flash zurückzulesen erfordert das Brechen des Leseschutzes per `--crack` (oder `-F`), was bauartbedingt die **erste 1-KB-Seite (0x000–0x3FF) löscht** und `0x400..` wiederherstellt; die erste Seite liest sich als gelöscht. `--flash` löscht immer voll und schreibt. „Jetzt flashen, später getrennt dumpen" kann auf diesem Silizium also nicht zerstörungsfrei sein — stattdessen in derselben Flash-Session verifizieren.
- **`lgt4222`** ist die langsame "Für die Ehre"-Route (~50 B/s): Schreiben geht, aber Verify ist unzuverlässig und Adresse 0x00FF verliert Bit 0. `--flash --no-verify` nutzen, und für garantiert korrektes Flashen `-c lgt` / `-c lgt232r`.
- **Der LGT-SWD-Takt ist fest** (Bitbang, feste Rate); `--sck` hat dort keine Wirkung.
- **LGT-SWD braucht einen H-Serien-Chip** (FT232H / FT2232H / FT4232H / HP). Die SWD-Init sendet MPSSE-Kommandos, die nur die H-Serie kennt, und läuft daher nicht auf einem FT2232D.
- **Die Auto-Erkennung der HP-Serie braucht einen aktuellen D2XX-Treiber**; mit älterem Treiber laufen die Chips weiterhin über explizites `-c mpsse`.
- **FT232RN und FT245R/RN haben keinen eigenen D2XX-Typcode.** Die RN-Varianten melden sich als FT232R (Drop-in-Ersatz); meldet die Enumeration einen unbekannten Typ, hilft explizites `-c bitbang`.

## Tests

**Unit-Tests** (ohne Hardware, über CTest):

```
cmake --build build
ctest --test-dir build
```

**Hardware-Testsuite** (ein echter Chip am C232HD) — ein plattformübergreifender Python-Runner und ein gleichwertiger PowerShell-Runner, beide mit automatischem Backup und Restore:

```
cd test/hardware
python hw_test.py --ftdude ../../build/Debug/ftdude.exe
# oder:  .\hw_test.ps1 -Ftdude ..\..\build\Debug\ftdude.exe
```

Details und Sicherheitshinweise in `test/hardware/README.md`.

## Roadmap

- [x] avrdude-Stil `-U`, EEPROM, Fuse-Dekodierung, rohes Binär, `-D` / `-n` / `-q` / `-B`
- [x] Plattformübergreifende Hardware- und Unit-Testsuiten
- [x] Motorola-S-Record (`:s`) lesen/schreiben — Datensätze S1/S2/S3 (1.8.0-alpha.2)
- [x] LGT-ID-/Config-Bereich lesen: `--id` liefert SWDID, Lock-Zustand und GUID zerstörungsfrei. Die Werks-Trimmwerte (RCMCAL/RCKCAL/VCAL) liegen in einem hardware-geladenen Info-Block, sind über SWD nicht adressierbar und überleben den Chip-Erase. Flash-Rücklesen erfordert `--crack` (opfert die erste 1-KB-Seite).
- [x] Mehrstufige Ausführlichkeit (`-v` Protokoll-Debug, `-vv` / `--trace` roher Transport-Byte-Trace)
- [x] `--led`-Status-LED auf jedem Transport: MPSSE-Low-Byte (AD4–7) und -High-Byte (AC0–7), FT232R-Sync-Bitbang (D4–7), FT4222-GPIO (1.8.0-alpha.7)
- [x] Phasen-spezifische LED-Muster — Löschen/Schreiben/Verifizieren/Lesen unterscheidbar, Fehler rastet ein — über den `set_led`-Hook der Flash-Schicht (1.8.0-alpha.8)
- [x] ~~Experimenteller `c0-c3`-CBUS-Bus für die Onboard-LEDs von FT232R-Platinen (1.8.0-alpha.9)~~ — **in 1.8.0-alpha.12 entfernt**: CBUS-Bitbang (0x20) koexistiert nicht mit Sync-Bitbang-ISP (0x04); in der Praxis bestätigt

## Mitmachen

Beiträge sind willkommen. Repo forken, Feature-Branch anlegen, committen und einen Pull Request öffnen:

1. Projekt forken
2. Feature-Branch anlegen (`git checkout -b feature/tolles`)
3. Änderungen committen (`git commit -m 'Tolles Feature ergänzt'`)
4. Branch pushen (`git push origin feature/tolles`)
5. Pull Request öffnen

## Lizenz

Veröffentlicht unter der **MIT-Lizenz**. Den vollen Text gibt es in [`LICENSE`](LICENSE).

## Danksagung

- [avrdude](https://github.com/avrdudes/avrdude) — die CLI-Konventionen, denen ftdude folgt
- [avr-libc](https://github.com/avrdudes/avr-libc) — die Fuse-Bit-Definitionen, aus denen die Dekodier-Tabellen erzeugt werden
- [dbuezas/lgt8fx](https://github.com/dbuezas/lgt8fx) — LGT8F328P-Board-Support und SWD-Referenz
- [Flipper Zero](https://github.com/flipperdevices/flipperzero-firmware) — Grundlage für AVR-ISP-FAP
