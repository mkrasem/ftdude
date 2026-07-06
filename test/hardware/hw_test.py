#!/usr/bin/env python3
"""
ftdude Hardware-Testsuite  --  ATmega328P (Arduino Nano) via C232HD
====================================================================
Plattformunabhaengig (Windows/Linux/macOS). Prueft die komplette
ftdude-Funktionalitaet an echter Hardware und stellt den Chip danach
automatisch wieder her.

  Signatur, Flash (write/verify/dump; Intel-HEX + Rohbinaer, sowohl -U als auch
  --flash-bin/--dump-bin), EEPROM (write/verify/dump; read-diff), Fuses
  (lesen/dekodieren/per Name setzen), -D / -n / -q / -B, mehrere -U, Fehlerfaelle.

SICHERHEIT
  Vor den Schreibtests werden Flash + EEPROM gesichert und am Ende automatisch
  zurueckgeschrieben (auch bei Fehler/Abbruch -- via finally). Der Nano bleibt
  exakt wie vorgefunden, inkl. Bootloader. Der Fuse-Test setzt nur EESAVE und
  revertiert sofort (harmlos/reversibel); riskante Bits werden nie angefasst.
  Mit --no-restore bleibt das Test-Blink drauf (Bootloader dann weg -> in der
  Arduino-IDE "Bootloader brennen").

  Die -U-Tests laufen mit RELATIVEN Pfaden aus dem Testverzeichnis. Seit ftdude
  1.0 sind absolute Windows-Pfade (C:\\...) im -U-String ebenfalls sicher.

BEISPIELE
  python hw_test.py --ftdude ..\\..\\build\\Debug\\ftdude.exe
  python hw_test.py --ftdude ../../build/Debug/ftdude --sck 2000 --no-restore --yes
"""
import argparse
import ctypes
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))

USE_COLOR = True
_C = {"reset": "\033[0m", "green": "\033[32m", "red": "\033[31m",
      "cyan": "\033[36m", "yellow": "\033[33m", "white": "\033[97m", "gray": "\033[90m"}


def _enable_windows_vt():
    """ANSI-Escapes unter Windows freischalten (VT-Processing). Erfolg zurueckgeben."""
    if os.name != "nt":
        return True
    try:
        k = ctypes.windll.kernel32
        h = k.GetStdHandle(-11)
        mode = ctypes.c_uint32()
        if not k.GetConsoleMode(h, ctypes.byref(mode)):
            return False
        return bool(k.SetConsoleMode(h, mode.value | 0x0004))
    except Exception:
        return False


def col(text, color):
    return (_C[color] + text + _C["reset"]) if USE_COLOR else text


def resolve_ftdude(arg):
    """ftdude-Binary finden: expliziter Pfad, dann PATH, dann ueblicher Build-Ort relativ zum Skript."""
    exe = "ftdude.exe" if os.name == "nt" else "ftdude"
    exe_old = "ftdude.exe" if os.name == "nt" else "ftdude"
    if os.sep in arg or (os.altsep and os.altsep in arg):
        return os.path.abspath(arg) if os.path.isfile(arg) else None
    w = shutil.which(arg)
    if w:
        return w
    for name in (exe, exe_old):
        for rel in (("..", "..", "build", "Debug", name),
                    ("..", "..", "build", "Release", name),
                    ("..", "..", "build", name),
                    ("..", "..", name)):
            c = os.path.join(HERE, *rel)
            if os.path.isfile(c):
                return os.path.abspath(c)
    return None

# relative Fixture-/Temp-Pfade (kein Laufwerksbuchstabe -> -U-tauglich)
BLINK_HEX = os.path.join("fixtures", "blink328.hex")
BLINK_BIN = os.path.join("fixtures", "blink328.bin")
EE_HEX    = os.path.join("fixtures", "eeprom_test.hex")
EE_HEX2   = os.path.join("fixtures", "eeprom_test2.hex")
BK_FLASH  = "backup_flash.hex"
BK_EE     = "backup_eeprom.hex"
RB_HEX    = "_rb.hex"
RB_BIN    = "_rb.bin"
RB_EE     = "_rb_ee.hex"

FTDUDE = "ftdude"
COMMON = []


class T:
    passed = 0
    failed = 0
    skipped = 0


def _run(argv):
    p = subprocess.run(FTDUDE + argv, stdout=subprocess.PIPE,
                       stderr=subprocess.PIPE, universal_newlines=True, errors="replace")
    return (p.stdout or "") + (p.stderr or ""), p.returncode


def run(args):
    """ftdude mit COMMON-Praefix; gibt (kombinierte Ausgabe, Returncode)."""
    return _run(COMMON + args)


def run_raw(args):
    """ftdude mit expliziten Args (ohne COMMON)."""
    return _run(args)


def val(args):
    """ftdude mit COMMON; nur stdout, getrimmt (fuer -U ...:r:-)."""
    p = subprocess.run(FTDUDE + COMMON + args, stdout=subprocess.PIPE,
                       stderr=subprocess.DEVNULL, universal_newlines=True, errors="replace")
    return (p.stdout or "").strip()


def ok(name, cond, info=""):
    if cond:
        T.passed += 1
        print(col("  [PASS] " + name, "green"))
    else:
        T.failed += 1
        print(col("  [FAIL] " + name + ("   " + info if info else ""), "red"))


def skip(name):
    T.skipped += 1
    print(col("  [SKIP] " + name, "yellow"))


def sec(s):
    print("\n" + col("== " + s + " ==", "cyan"))


def read_bytes(path):
    with open(path, "rb") as f:
        return f.read()


def bin_prefix_eq(ref, got):
    """got existiert und beginnt mit dem kompletten Inhalt von ref."""
    if not os.path.exists(got):
        return False
    a = read_bytes(ref)
    b = read_bytes(got)
    return len(b) >= len(a) and b[:len(a)] == a


def main():
    global FTDUDE, COMMON, USE_COLOR
    ap = argparse.ArgumentParser(description="ftdude Hardware-Testsuite")
    ap.add_argument("--ftdude", default="ftdude", help="Pfad zur ftdude-Executable")
    ap.add_argument("--prog", default="c232hd", help="-c Programmer ('' = auto-detect)")
    ap.add_argument("--sck", type=int, default=1000, help="--sck in kHz")
    ap.add_argument("--part", default="m328p")
    ap.add_argument("--no-restore", action="store_true", help="Nano nicht zuruecksetzen (Blink bleibt)")
    ap.add_argument("--skip-fuse-write", action="store_true", help="echten EESAVE-Toggle ueberspringen")
    ap.add_argument("--yes", action="store_true", help="keine Rueckfrage")
    ap.add_argument("--no-color", action="store_true", help="Farb-Ausgabe abschalten")
    a = ap.parse_args()

    if a.no_color:
        USE_COLOR = False
    elif os.environ.get("FORCE_COLOR"):
        USE_COLOR = True
    else:
        USE_COLOR = (os.environ.get("NO_COLOR") is None) and sys.stdout.isatty() and _enable_windows_vt()

    resolved = resolve_ftdude(a.ftdude)
    if not resolved:
        print("ftdude nicht gefunden: '%s'" % a.ftdude)
        print("  -> mit --ftdude <pfad> angeben, z.B.:")
        print("     python hw_test.py --ftdude %s" % os.path.join('..', '..', 'build', 'Debug', 'ftdude.exe'))
        return 2
    # .py targets (e.g. mock_ftdude.py) are launched through the Python
    # interpreter -- required on Windows and on noexec filesystems.
    FTDUDE = [sys.executable, resolved] if resolved.lower().endswith(".py") else [resolved]
    COMMON = ["-p", a.part] + (["-c", a.prog] if a.prog else []) + ["--sck", str(a.sck)]
    pflag = (["-c", a.prog] if a.prog else [])

    os.chdir(HERE)  # relative Pfade zeigen ins Testverzeichnis; haelt -U-Dateiargumente frei von Laufwerksbuchstaben

    print(col("ftdude HW-Test (Part=%s, Prog=%s, SCK=%dkHz)" % (a.part, a.prog or "auto", a.sck), "white"))
    print("ftdude: " + " ".join(FTDUDE))

    # ---------- Preflight ----------
    sec("Preflight")
    sig = val(["-U", "signature:r:-:h"])
    print("  signature: " + sig)
    if "0x1E" not in sig:
        print(col("  Kein Ziel / keine Signatur -- Verkabelung pruefen. Abbruch.", "red"))
        return 1
    if "0x1E 0x95 0x0F" not in sig and not a.yes:
        print(col("  WARNUNG: Signatur passt nicht zu m328p (%s). Mit --yes trotzdem." % sig, "yellow"))
        return 1
    if not a.yes:
        print(col("Diese Suite SCHREIBT Flash/EEPROM/EESAVE auf den Chip (mit Backup+Restore am Ende).", "yellow"))
        if input("Fortfahren? [y/N] ").strip().lower() not in ("y", "yes"):
            print("Abgebrochen.")
            return 0

    # ---------- Backup ----------
    sec("Backup (Flash + EEPROM)")
    _, c1 = run(["--dump", BK_FLASH])
    ok("flash backup", c1 == 0 and os.path.exists(BK_FLASH), "code=%d" % c1)
    _, c2 = run(["--eeprom-dump", BK_EE])
    ok("eeprom backup", c2 == 0 and os.path.exists(BK_EE), "code=%d" % c2)
    did_backup = os.path.exists(BK_FLASH)
    if not did_backup:
        print(col("  Backup fehlgeschlagen -- ohne Backup keine Schreibtests. Abbruch.", "red"))
        return 1
    hf_orig = val(["-U", "hfuse:r:-:h"])
    print("  fuses: lfuse=%s hfuse=%s efuse=%s"
          % (val(["-U", "lfuse:r:-:h"]), hf_orig, val(["-U", "efuse:r:-:h"])))

    try:
        # ---------- Identitaet + Fuses lesen ----------
        sec("Identitaet + Fuses lesen")
        ok("signature = 1E 95 0F", "0x1E 0x95 0x0F" in sig)
        ok("--id", run(["--id"])[1] == 0)
        ok("--fuses (Decode-Tabelle)", run(["--fuses"])[1] == 0)
        lf = val(["-U", "lfuse:r:-:h"])
        ok("-U lfuse:r liefert Hexwert", lf.startswith("0x") and len(lf) == 4, "got '%s'" % lf)
        multi = val(["-U", "hfuse:r:-:h", "-U", "lfuse:r:-:h"])
        ok("mehrere -U (2 Werte)", len([x for x in multi.splitlines() if "0x" in x]) >= 2, "got '%s'" % multi)

        # ---------- Flash: Intel-HEX ----------
        sec("Flash (Intel-HEX)")
        o, c = run(["--flash", BLINK_HEX])
        ok("--flash blink (+auto-verify)", c == 0 and "verified" in o, "code=%d" % c)
        o, c = run(["-U", "flash:v:%s:i" % BLINK_HEX])
        ok("-U flash:v (standalone verify)", c == 0, "code=%d" % c)
        _, d = run(["--dump", RB_HEX])
        o, c = run(["-U", "flash:v:%s:i" % RB_HEX])
        ok("--dump round-trip (Chip == Dump)", d == 0 and c == 0)
        _, c = run(["--verify", RB_HEX])
        ok("--verify (Convenience)", c == 0)

        # ---------- Flash: Rohbinaer (-U und die neuen --flash-bin/--dump-bin) ----------
        sec("Flash (Rohbinaer)")
        _, w = run(["-U", "flash:w:%s:r" % BLINK_BIN])
        o, c = run(["-U", "flash:v:%s:i" % BLINK_HEX])
        ok("-U flash:w:...:r == HEX", w == 0 and c == 0, "w=%d v=%d" % (w, c))
        _, w = run(["--flash-bin", BLINK_BIN])
        o, c = run(["-U", "flash:v:%s:i" % BLINK_HEX])
        ok("--flash-bin == HEX", w == 0 and c == 0, "w=%d v=%d" % (w, c))
        _, r = run(["--dump-bin", RB_BIN])
        ok("--dump-bin round-trip", r == 0 and bin_prefix_eq(BLINK_BIN, RB_BIN), "code=%d" % r)
        _, r = run(["-U", "flash:r:%s:r" % RB_BIN])
        ok("-U flash:r:...:r round-trip", r == 0 and bin_prefix_eq(BLINK_BIN, RB_BIN), "code=%d" % r)

        # ---------- -D (kein Auto-Erase) ----------
        sec("-D (kein Auto-Erase)")
        o, c = run(["-D", "--flash", BLINK_HEX])
        ok("-D flash (ueberspringt Erase, verify ok)", c == 0 and "Skipping chip erase" in o, "code=%d" % c)

        # ---------- EEPROM ----------
        sec("EEPROM")
        o, c = run(["--eeprom", EE_HEX])
        ok("--eeprom write (+auto-verify)", c == 0 and "verified" in o, "code=%d" % c)
        o, c = run(["--eeprom-verify", EE_HEX])
        ok("--eeprom-verify", c == 0)
        o, _ = run(["--eeprom", EE_HEX])
        ok("read-diff: unveraendert -> 0 changed", "0 changed" in o, o.strip())
        o, _ = run(["--eeprom", EE_HEX2])
        ok("read-diff: 3 Bytes anders -> 3 changed", "3 changed" in o, o.strip())
        _, d = run(["--eeprom-dump", RB_EE])
        _, c = run(["--eeprom-verify", RB_EE])
        ok("EEPROM dump round-trip", d == 0 and c == 0)

        # ---------- Fuses per Name ----------
        sec("Fuses per Name (--fuses-set)")
        o, _ = run(["--fuses-set", "EESAVE=0", "-n"])
        hf_dry = val(["-U", "hfuse:r:-:h"])
        ok("--fuses-set -n (Dry-Run, KEINE Aenderung)",
           "[dry-run]" in o and hf_dry == hf_orig, "hfuse=%s" % hf_dry)
        if a.skip_fuse_write:
            skip("--fuses-set EESAVE toggle (echtes Schreiben)")
        else:
            _, c = run(["--fuses-set", "EESAVE=0"])
            v0 = int(val(["-U", "hfuse:r:-:h"]), 16)
            ok("--fuses-set EESAVE=0 setzt hfuse Bit 3", c == 0 and ((v0 >> 3) & 1) == 0)
            _, c = run(["--fuses-set", "EESAVE=1"])
            v1 = val(["-U", "hfuse:r:-:h"])
            ok("--fuses-set EESAVE=1 revertiert (== Original %s)" % hf_orig,
               c == 0 and v1 == hf_orig, "hfuse=%s" % v1)

        # ---------- Flags: -q / -n / -B ----------
        sec("Flags (-q / -n / -B)")
        o, _ = run(["-q", "--id"])
        ok("-q unterdrueckt Banner", "ftdude v" not in o)
        o, _ = run(["-n", "--flash", BLINK_HEX])
        dry = "[dry-run]" in o
        _, c = run(["-U", "flash:v:%s:i" % BLINK_HEX])   # blink war schon drauf -> -n darf nichts geaendert haben
        ok("-n Trockenlauf (Meldung + nichts geschrieben)", dry and c == 0, "dry=%s verify=%d" % (dry, c))
        _, c = run_raw(["-p", a.part] + pflag + ["-B", "500kHz", "--id"])
        ok("-B 500kHz --id", c == 0, "code=%d" % c)

        # ---------- Fehlerfaelle / Sicherheit ----------
        sec("Fehlerfaelle / Sicherheit")
        o, c = run_raw(["-p", "m8"] + pflag + ["--sck", str(a.sck), "--flash", BLINK_HEX])
        ok("falsches -p wird abgelehnt (sig mismatch)",
           c != 0 and "signature mismatch" in o, "code=%d" % c)
        o, _ = run_raw(["-p", "?"])
        ok("-p ? listet Teile (m2560 dabei)", "m2560" in o)

    finally:
        sec("Restore")
        if not did_backup:
            print(col("  (kein Backup in diesem Lauf -- nichts zu restaurieren)", "gray"))
        elif a.no_restore:
            print(col("  --no-restore: Test-Blink + EEPROM bleiben auf dem Chip.", "yellow"))
            print(col("  Bootloader ist damit weg -> Arduino-IDE 'Bootloader brennen' holt ihn zurueck.", "yellow"))
        else:
            run(["--flash", BK_FLASH])
            print(col("  Flash wiederhergestellt (inkl. Bootloader)", "cyan"))
            run(["--eeprom", BK_EE])
            print(col("  EEPROM wiederhergestellt", "cyan"))
        for f in (RB_HEX, RB_BIN, RB_EE):
            try:
                os.remove(f)
            except OSError:
                pass

    print(col("\nErgebnis: %d PASS, %d FAIL, %d SKIP" % (T.passed, T.failed, T.skipped), "white"))
    if T.failed == 0 and T.passed > 0:
        print(col("Alle Tests bestanden.", "green"))
    return 1 if T.failed else 0


if __name__ == "__main__":
    sys.exit(main())
