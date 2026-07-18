# ftdude

*Ein Kommandozeilen-Flasher im avrdude-Stil für FTDI- und LGT-Programmer.*

![C11](https://img.shields.io/badge/C-11-00599C?logo=c&logoColor=white)
![CMake](https://img.shields.io/badge/CMake-3.15+-064F8C?logo=cmake&logoColor=white)
![Platform](https://img.shields.io/badge/platform-Windows%20|%20Linux%20|%20macOS-4c4c4c)
![Version](https://img.shields.io/badge/version-1.8.0--alpha.10-orange)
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

#### Status-LED (optional, experimentell)

Das Standard-C232HD hat rote/grüne LEDs in der Steckerhaube, aber sie hängen an den TXLED#/RXLED#-Ausgängen des FT232H — das sind **UART-Modus-Aktivitätssignale**: sie pulsen nicht bei MPSSE-Verkehr (SPI/SWD) und liegen nicht auf den Litzen, können also das Flashen nicht anzeigen.

Für eine treibbare Statusanzeige eine LED (+ ~330 Ω nach GND) an eine freie ADBUS-Litze legen — **grau (DTR# / AD4)** ist bei jedem Transport frei. Weil AD4 im selben MPSSE-*Set-Data-Bits-Low-Byte*-Wort wie SCK/MOSI/SWD mitläuft, lässt es sich phasengenau schalten (z. B. Blinken beim Löschen, Dauerlicht beim Schreiben, Dauerlicht bei Verify-OK, schnelles Blinken bei Fehler) — mit exaktem Timing und ohne EEPROM-Änderung. Die Ausgangs-Treiberstärke ist per FT_PROG wählbar (4/8/12/16 mA, Standard 4 mA).

Löt-freie Plug-and-Play-Alternative: statt des Kabels ein **FT232H-/FT2232H-Breakout** verwenden. Dort sind die ACBUS-Pins (C0–C7) auf Stiftleisten herausgeführt und softwaretreibbar (FT232H-High-Byte per *Set Data Bits High Byte* bzw. der freie zweite Kanal beim FT2232H) — eine LED (oder eine vorhandene Onboard-User-LED) steckt direkt auf einen Header-Pin.

*(`--led <pin>` deckt seit 1.8.0-alpha.7 **alle Transporte** ab: `4-7` / `ad4-ad7` = MPSSE-ADBUS (Low-Byte), `ac0-ac7` = MPSSE-ACBUS per *Set Data Bits High Byte* (H-Serie; FT2232D nur AC0–3; auf FT4232H abgelehnt — kein High-Byte), `d4-d7` = FT232R-Sync-Bitbang, `g0-g3` = FT4222-GPIO (`ft4222`: g0–g2, GPIO3 ist RESET; `lgt4222`: nur g3), und — **experimentell** seit 1.8.0-alpha.9 — `c0-c3` = FT232R-CBUS-Bitbang für die Onboard-LEDs gängiger Adapterplatinen (siehe unten). Unpassende Pin-Transport-Kombinationen brechen beim Öffnen mit klarer Meldung ab. Der Standard-Build bleibt byteidentisch, wenn `--led` fehlt.)*

**Status-LED-Optionen je Interface.** Die eingebauten TX/RX-LEDs sind auf jedem Gerät UART-only, aber jedes Interface bietet freie, softwaretreibbare Pins:

| Interface (Chip) | Transporte | Freie treibbare Pins | Getrieben über |
|---|---|---|---|
| FT232H (C232HD, Breakout) | `mpsse` `lgt` `lgtfast` | AD4–AD7, plus alle ACBUS AC0–AC7 | Set Data Bits Low / High Byte |
| FT2232H (Mini-Modul, Breakout) | `mpsse`/`ft2232` `lgt` `lgtfast` | AD4–7, AC0–7, **und der komplette zweite Kanal** | Low-/High-Byte; Kanal B separat |
| FT4232H / FT4232HA | `mpsse`/`ft4232` `lgt` `lgtfast` | AD4–7 des aktiven Kanals (kein High-Byte), + 3 weitere Kanäle | Low-Byte; andere Kanäle separat |
| FT2232D | `mpsse`/`ft2232d` (nur ISP) | AD4–7, AC0–3 (12-Bit-Port), + Kanal B | Low-Byte + 4-Bit-High-Byte |
| FT232R/RN, FT245R/RN, UM232R | `bitbang` `lgt232r` | D4–D7 (im Sync-Bitbang-Byte); CBUS0–3 (experimentell) | Richtungsmaske + Ausgabebyte; CBUS-Bitbang (0x20) |
| FT4222H (UMFT4222EV) | `ft4222` `lgt4222` | `ft4222`: g0–g2 (GPIO3 = RESET) · `lgt4222`: g3 | FT4222-GPIO-API (nicht MPSSE) |
| HP-Serie (232HP/233HP/2232HP/4232HP) | wie die Nicht-HP-Zwillinge | wie oben je Typ | wie oben |

Die H-Serie führt ACBUS über *Set Data Bits High Byte* (0x82) heraus; **FT4232H hat kein High-Byte je Kanal** (nur Low-Byte). Der **FT2232H ist am bequemsten** — ftdude treibt nur Kanal A, also sind die 16 Pins von Kanal B komplett frei für eine unabhängige LED. Der **FT4222H** ist der Sonderfall: kein MPSSE, eine LED läuft dort über die FT4222-GPIO-API auf eigenem Code-Pfad.

**Phasen-Muster** (seit 1.8.0-alpha.8): Während Flash-/EEPROM-Operationen zeigt die LED die Phase über den `set_led`-Hook der Flash-Schicht an — Dauerlicht beim Löschen, ein Umschalten je Page beim Schreiben, halbe Rate beim Verifizieren, viertel Rate beim Lesen. Ein erfolgreicher Lauf endet mit dunkler LED; ein Verify-Fehler rastet sie bis zum Ende des Laufs ein. Außerhalb dieser Operationen (z. B. `--id`) bleibt der Aktivitäts-Heartbeat aus alpha.1, dezimiert auf Bussen, wo ein Umschalten ein eigenes Kommando kostet (ACBUS 1/8, FT4222-GPIO 1/32). Löschen, Schreiben und Verifizieren sind damit auf der Werkbank auf einen Blick unterscheidbar.

**CBUS (experimentell, 1.8.0-alpha.9):** `--led c0-c3` treibt die FT232R-CBUS-Pins per CBUS-Bitbang (`FT_SetBitMode`, Modus 0x20) — auf den meisten Adapterplatinen liegen die Onboard-TX/RX-LEDs an CBUS0/CBUS1. Voraussetzung: den Pin in FT_Prog von der Werksfunktion (TXLED#/RXLED#) auf **I/O MODE** umstellen (EEPROM vor dem Schreiben sichern). Jeder Zustandswechsel kostet ein eigenes USB-Kommando, daher ist der Leerlauf-Heartbeat auf 1/1024 dezimiert; die Anzeige tragen die Phasen-Muster (ein Ereignis je Page). FTDI sagt die Koexistenz von CBUS-Bitbang nur mit dem **UART** zu — das Zusammenspiel mit dem **Sync-Bitbang** ist unspezifiziert. Das Fehlerbild ist laut, nicht still: Fällt der Hauptmodus, schlägt Programming-Enter/Verify beim ersten LED-Wechsel fehl. Plan B in dem Fall: nach jedem CBUS-Write den Sync-Bitbang neu setzen. Zuerst am Opferchip testen.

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

Vollständige Header-Karten für die vier Boards, die diesem Projekt am häufigsten begegnen — verifiziert gegen die FTDI-Board-Datenblätter (Dokumentnummern in der Quellenzeile unten). Die Zeilen folgen der Pin-Reihenfolge des Steckers; die verwürfelten Läufe — AC1 vor AC0 beim FT2232H, BD1 vor BD0 beim FT4232H — sind so sichtbar statt überraschend.

**FT2232H-Mini-Modul — CN2 (Kanal A + ACBUS).** Bus-Power braucht zwei Brückensätze: VBUS→VCC (CN3-1 nach CN3-3) und V3V3→VIO (CN2-1/3/5 nach CN2-11, CN2-21, CN3-12 und CN3-22).

| CN2-Pin | Signal | Nutzung durch ftdude |
|---|---|---|
| 1 · 3 · 5 | V3V3 | 3,3-V-Ausgang — für Bus-Power auf die VIO-Pins brücken |
| 2 · 4 · 6 | GND | Masse |
| 7 | AD0 | SCK (`mpsse`) · SWC (`lgt`, `lgtfast`) |
| 8 | RESET# | setzt den FT2232H selbst zurück — **nicht** das Target-RESET |
| 9 | AD2 | MISO (`mpsse`) · RSTN (`lgt`) · SWD-Sense (`lgtfast`, mit AD1 gebrückt) |
| 10 | AD1 | MOSI (`mpsse`) · SWD (`lgt`) · SWD-Treiber (`lgtfast`) |
| 11 · 21 | VIO | VCCIO-Einspeisung (Brücke von V3V3) |
| 12 | AD3 | RESET (`mpsse`) · frei (`lgt`) · RSTN (`lgtfast`) |
| 13 | AD5 | frei — `--led 5` |
| 14 | AD4 | frei — `--led 4` |
| 15 | AD7 | frei — `--led 7` |
| 16 | AD6 | frei — `--led 6` |
| 17 | AC1 | frei — `--led ac1` |
| 18 | AC0 | frei — `--led ac0` |
| 19 | AC3 | frei — `--led ac3` |
| 20 | AC2 | frei — `--led ac2` |
| 22 | AC4 | frei — `--led ac4` |
| 23 | AC6 | frei — `--led ac6` |
| 24 | AC5 | frei — `--led ac5` |
| 25 | SUSPEND# | Statusausgang des Chips — nicht als LED-Pin nutzbar |
| 26 | AC7 | frei — `--led ac7` |

**FT2232H-Mini-Modul — CN3 (Versorgung, EEPROM, Kanal B):**

| CN3-Pin | Signal | Nutzung durch ftdude |
|---|---|---|
| 1 | VBUS | USB-5-V-Ausgang — für Bus-Power nach CN3-3 brücken |
| 2 · 4 | GND | Masse |
| 3 | VCC | 5-V-Reglereingang (von CN3-1 oder externer Versorgung) |
| 5 · 6 · 7 | CS · CLK · DATA | Konfigurations-EEPROM — unbeschaltet lassen |
| 8 | PWREN# | Statusausgang des Chips |
| 9–17 | BC7…BC0 | Kanal-B-ACBUS, komplett frei: 9=BC7 10=BC6 11=BC5 13=BC4 14=BC3 15=BC2 16=BC1 17=BC0 |
| 12 · 22 | VIO | VCCIO-Einspeisung (Brücke von V3V3) |
| 18–26 | BD7…BD0 | Kanal-B-ADBUS, komplett frei (z. B. unabhängige LED): 18=BD7 19=BD6 20=BD5 21=BD4 23=BD3 24=BD2 25=BD1 26=BD0 |

**FT4232H-Mini-Modul — CN2 (Kanäle A und B).** Gleiche Bus-Power-Brücken wie beim FT2232H-Modul: VBUS→VCC (CN3-1 nach CN3-3), V3V3→VIO (CN2-1/3/5 nach CN2-11, CN2-21, CN3-12 und CN3-22). Der Chip hat keinen ACBUS — `--led ac*` wird beim Öffnen abgewiesen; die LED-Pins sind AD4–AD7.

| CN2-Pin | Signal | Nutzung durch ftdude |
|---|---|---|
| 1 · 3 · 5 | V3V3 | 3,3-V-Ausgang — für Bus-Power auf die VIO-Pins brücken |
| 2 · 4 · 6 | GND | Masse |
| 7 | AD0 | SCK (`mpsse`/`ft4232`) · SWC (`lgt`, `lgtfast`) |
| 8 | RESET# | setzt den FT4232H selbst zurück — **nicht** das Target-RESET |
| 9 | AD2 | MISO (`mpsse`) · RSTN (`lgt`) · SWD-Sense (`lgtfast`, mit AD1 gebrückt) |
| 10 | AD1 | MOSI (`mpsse`) · SWD (`lgt`) · SWD-Treiber (`lgtfast`) |
| 11 · 21 | VIO | VCCIO-Einspeisung (Brücke von V3V3) |
| 12 | AD3 | RESET (`mpsse`) · frei (`lgt`) · RSTN (`lgtfast`) |
| 13 | AD5 | frei — `--led 5` |
| 14 | AD4 | frei — `--led 4` |
| 15 | AD7 | frei — `--led 7` |
| 16 | AD6 | frei — `--led 6` |
| 17–24 · 26 | BD1…BD7 | Kanal B (MPSSE-fähig), komplett frei: 17=BD1 18=BD0 19=BD3 20=BD2 22=BD4 23=BD6 24=BD5 26=BD7 |
| 25 | SUSPEND# | Statusausgang des Chips |

**FT4232H-Mini-Modul — CN3 (Versorgung, EEPROM, Kanäle C und D):**

| CN3-Pin | Signal | Nutzung durch ftdude |
|---|---|---|
| 1 | VBUS | USB-5-V-Ausgang — für Bus-Power nach CN3-3 brücken |
| 2 · 4 | GND | Masse |
| 3 | VCC | 5-V-Reglereingang |
| 5 · 6 · 7 | CS · CLK · DATA | Konfigurations-EEPROM — unbeschaltet lassen |
| 8 | PWREN# | Statusausgang des Chips |
| 9–17 | DD7…DD0 | Kanal D (nur UART/Bitbang), frei: 9=DD7 10=DD6 11=DD5 13=DD4 14=DD3 15=DD2 16=DD1 17=DD0 |
| 12 · 22 | VIO | VCCIO-Einspeisung (Brücke von V3V3) |
| 18–26 | CD7…CD0 | Kanal C (nur UART/Bitbang), frei: 18=CD7 19=CD6 20=CD5 21=CD4 23=CD3 24=CD2 25=CD1 26=CD0 |

**UMFT4222EV — JP5 (SPI-Seite) und JP4 (GPIO-Seite).** Mode 0 für ftdude: JP2 und JP3 jeweils in Stellung 2-3 (DCNF0 = DCNF1 = 0). Bus-Power: JP9 gesteckt (Default); 3,3-V-I/O: JP8 gesteckt (VOUT3V3→VCCIO).

| JP5-Pin | Signal | Nutzung durch ftdude |
|---|---|---|
| 1 | VCCIO | I/O-Versorgung — per JP8 aus VOUT3V3 gespeist |
| 2 | VOUT3V3 | 3,3-V-Ausgang (insgesamt ≤ 100 mA) — Target-VCC, ICSP 2 |
| 3 · 6 · 10 · 12 | GND | Masse — ICSP 6 |
| 4 | IO3 | Quad-SPI-Bit 3 — frei |
| 5 | IO2 | Quad-SPI-Bit 2 — frei |
| 7 | MOSI | MOSI (`ft4222`) — ICSP 4 |
| 8 | MISO | MISO (`ft4222`) — ICSP 1 |
| 9 | SCK | SCK (`ft4222`) — ICSP 3 |
| 11 | RESET# | setzt den FT4222H selbst zurück — **nicht** das Target-RESET |

| JP4-Pin | Signal | Nutzung durch ftdude |
|---|---|---|
| 1 | VBUS | USB-5-V-Ausgang |
| 2 | VCCIN | Chip-Versorgung — per JP9 aus VBUS (Default) |
| 3 · 8 · 12 | GND | Masse |
| 4 | GPIO0 | SWC (`lgt4222`) · `--led g0` (`ft4222`) |
| 5 | GPIO1 | SWD (`lgt4222`) · `--led g1` (`ft4222`) |
| 6 | GPIO2 | RSTN (`lgt4222`) · `--led g2` (`ft4222`) — ab Werk SUSP_OUT, wird beim Öffnen freigegeben |
| 7 | GPIO3 | Target-RESET (`ft4222`, ICSP 5) · `--led g3` (`lgt4222`) |
| 9 | SS0O | Hardware-Chipselect — von ftdude ungenutzt |
| 10 | BCD_DET | Ladeport-Erkennung — frei |
| 11 | SS | Slave-Select-Eingang — im Master-Betrieb laut Datenblatt auf High legen |

**UM232R (24-Pin-DIP).** J2 gesteckt = Bus-Power (Default); J1 in Stellung 1-2 = 3,3-V-I/O. Die CBUS-Pins liegen auf den DIP-Pins — Onboard-LEDs hat das UM232R keine.

| DIP-Pin | Signal | Nutzung durch ftdude |
|---|---|---|
| 1 | TXD = D0 | SCK (`bitbang`) · SWC (`lgt232r`) — ICSP 3 |
| 2 | DTR# = D4 | frei — `--led d4` |
| 3 | RTS# = D2 | MISO (`bitbang`) — ICSP 1 |
| 4 | VIO | I/O-Pegel; J1 1-2 = 3,3 V — Target-VCC-Abgriff, ICSP 2 |
| 5 | RXD = D1 | MOSI (`bitbang`) · SWD (`lgt232r`) — ICSP 4 |
| 6 | RI# = D7 | frei — `--led d7` |
| 7 · 24 | GND | Masse — ICSP 6 |
| 8 | DSR# = D5 | frei — `--led d5` |
| 9 | DCD# = D6 | frei — `--led d6` |
| 10 | CTS# = D3 | RESET (`bitbang`) · RSTN (`lgt232r`) — ICSP 5 |
| 11 | CB4 | CBUS4 — kein `--led` (nur c0–c3) |
| 12 | CB2 | `--led c2` (vorher per FT_Prog auf I/O MODE stellen) |
| 13 | SLD | USB-Schirm |
| 14 | USB | USB-5-V-Ausgang |
| 15 · 21 | VCC | Versorgungsschiene des Moduls |
| 16 · 17 | PU2 · PU1 | nur für Self-Power-Beschaltung |
| 18 | CB3 | `--led c3` (vorher per FT_Prog auf I/O MODE stellen) |
| 19 | 3V3 | 3,3-V-Ausgang (≤ 50 mA) |
| 20 | RST# | setzt den FT232R selbst zurück — **nicht** das Target-RESET |
| 22 | CB1 | `--led c1` — ab Werk RXLED# |
| 23 | CB0 | `--led c0` — ab Werk TXLED# |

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

```
# FTDI automatisch erkennen, flashen und verifizieren (Intel-HEX)
ftdude -p m328p --flash blink.hex

# Expliziter Programmer und ISP-Takt; rohes Binär
ftdude -c c232hd -p m328p -B 1MHz --flash-bin firmware.bin

# Motorola-S-Record — eigene Flags (wie --flash-bin)
ftdude -c c232hd -p m328p --flash-srec firmware.srec
ftdude -c c232hd -p m328p --dump-srec backup.srec

# ELF direkt von avr-gcc — kein objcopy noetig (wird auch auto-erkannt)
ftdude -c c232hd -p m328p --flash firmware.elf

# Maschinenlesbares NDJSON auf stdout (Menschen-Log auf stderr) — fuer Skripte/GUIs
ftdude -c lgt -p m328p --flash fw.hex --json

# Eine Fuse lesen (Wert nach stdout), dann EESAVE über Namen setzen
ftdude -c c232hd -p m328p -U hfuse:r:-:h
ftdude -c c232hd -p m328p --fuses-set EESAVE=0

# Flash in Datei sichern, Schreiben trocken proben, alle Chips listen
ftdude -c c232hd -p m328p --dump backup.hex
ftdude -c c232hd -p m328p -n --flash new.hex
ftdude -c mpsse -p m328p --id --trace       # roher Transport-Byte-Trace (Debug)
ftdude -c lgt -p m328p --id                 # LGT: SWDID, Lock-Zustand, GUID (zerstörungsfrei)
ftdude -c lgt -p m328p --dump out.hex -F    # LGT: Leseschutz brechen (1. KB weg), 0x400.. retten
ftdude -c lgt -p m328p --crack              # LGT: derselbe crack, alleinstehend (1. KB weg)
ftdude -p ?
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
- [x] Experimenteller `c0-c3`-CBUS-Bus für die Onboard-LEDs von FT232R-Platinen (CBUS-Bitbang 0x20; Koexistenz mit Sync-Bitbang bank-offen) (1.8.0-alpha.9)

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
