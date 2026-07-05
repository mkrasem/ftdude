#!/usr/bin/env python3
# gen_fuse_table.py
# -----------------------------------------------------------------------------
# Erzeugt src/common/fuse_table.h aus den avr-libc-Device-Headern (iomXX.h).
# Diese Header definieren pro Teil die Fuse-Bits autoritativ, z.B.:
#     #define FUSE_SPIEN (unsigned char)~_BV(5)  /* ... */
# plus FUSE_MEMORY_SIZE, LFUSE/HFUSE/EFUSE_DEFAULT und SIGNATURE_0..2.
#
# Voraussetzung: avr-libc-Header vorhanden (z.B. /usr/lib/avr/include/avr).
#   Debian/Ubuntu:  apt-get install gcc-avr avr-libc
#
# Aufruf (aus dem ftdude-Wurzelverzeichnis):
#   python3 tools/gen_fuse_table.py [AVR_INCLUDE_DIR]
# Standardpfad fuer AVR_INCLUDE_DIR: /usr/lib/avr/include/avr
#
# Abgedeckt werden alle Teile aus src/common/part.c (per Name -> Header). Teile
# ohne Header (z.B. LGT-Klone) fehlen bewusst -> --fuses zeigt fuer die die
# Rohwerte. Das Fuse-*Layout* haengt am Teil (Header), nicht an der Signatur;
# Sig-Abweichungen zwischen part.c und Header werden nur gemeldet, nicht
# ausgeschlossen (A/P-Varianten teilen dasselbe Layout).
import re, os, sys

AVRDIR = sys.argv[1] if len(sys.argv) > 1 else "/usr/lib/avr/include/avr"
HERE = os.path.dirname(os.path.abspath(__file__))
PART_C = os.path.join(HERE, "..", "src", "common", "part.c")
OUT_H = os.path.join(HERE, "..", "src", "common", "fuse_table.h")

# Kanon-Teile aus part.c tragen keinen // Name-Kommentar -> hier explizit.
CANON = [("m328p", "ATmega328P"), ("m328pb", "ATmega328PB"), ("m168p", "ATmega168P"),
         ("m88p", "ATmega88P"), ("m8", "ATmega8"), ("t85", "ATtiny85")]


def parse_header(path):
    nbytes = 2; sec = None; bits = []; deflt_expr = {}; sig = [None, None, None]
    secmap = {'low': 0, 'high': 1, 'extended': 2}
    for ln in open(path, errors='ignore'):
        mc = re.search(r'/\*\s*(Low|High|Extended)\s+Fuse Byte', ln)
        if mc:
            sec = mc.group(1).lower(); continue
        if 'Lock Bit' in ln:
            sec = None
        m = re.match(r'#define\s+FUSE_MEMORY_SIZE\s+(\d+)', ln)
        if m:
            nbytes = int(m.group(1)); continue
        m = re.match(r'#define\s+(L|H|E)FUSE_DEFAULT\s+(.*)', ln)
        if m:
            deflt_expr[{'L': 0, 'H': 1, 'E': 2}[m.group(1)]] = m.group(2); continue
        m = re.match(r'#\s*define\s+SIGNATURE_([012])\s+(0x[0-9A-Fa-f]+)', ln)
        if m and sig[int(m.group(1))] is None:
            sig[int(m.group(1))] = int(m.group(2), 16); continue
        if sec in secmap:
            m = re.match(r'#define\s+FUSE_(\w+)\s+\(unsigned char\)~_BV\((\d+)\)\s*(?:/\*\s*(.*?)\s*\*/)?', ln)
            if m:
                bits.append((m.group(1), secmap[sec], int(m.group(2)), (m.group(3) or '').strip()))
    defs = [0xFF, 0xFF, 0xFF]
    for by, expr in deflt_expr.items():
        toks = re.findall(r'FUSE_(\w+)', expr); hexlit = re.search(r'0x[0-9A-Fa-f]+', expr)
        if toks:
            v = 0xFF
            for t in toks:
                for (bn, bby, bbit, _) in bits:
                    if bn == t and bby == by:
                        v &= (~(1 << bbit)) & 0xFF
            defs[by] = v
        elif hexlit:
            defs[by] = int(hexlit.group(0), 16)
    return nbytes, defs, bits, sig


def header_for(full):
    if full.startswith("ATmega"):  return "iom" + full[6:].lower() + ".h"
    if full.startswith("ATtiny"):  return "iotn" + full[6:].lower() + ".h"
    if full.startswith("AT90USB"): return "iousb" + full[7:].lower() + ".h"
    if full.startswith("AT90CAN"): return "iocan" + full[7:].lower() + ".h"
    if full.startswith("AT90PWM"): return "iopwm" + full[7:].lower() + ".h"
    if full.startswith("AT90S"):   return "io" + full[5:].lower() + ".h"
    if full.startswith("AT"):      return "io" + full[2:].lower() + ".h"
    return "io" + full.lower() + ".h"


def esc(s):
    return s.replace('\\', '\\\\').replace('"', '\\"')


def main():
    if not os.path.isdir(AVRDIR):
        sys.exit(f"AVR-Include-Verzeichnis nicht gefunden: {AVRDIR} (avr-libc installiert?)")
    parts = [(s, f, None) for s, f in CANON]
    for line in open(PART_C):
        m = re.match(r'\s*\{"([a-z0-9]+)",\s*\d+,\s*\d+,\s*\{([^}]+)\}.*//\s*(\S+)', line)
        if m:
            psig = [int(x, 16) for x in re.findall(r'0x[0-9A-Fa-f]+', m.group(2))]
            parts.append((m.group(1), m.group(3), psig))

    seen = set(); layouts = []; keymap = {}; name2li = []; mism = 0
    for short, full, psig in parts:
        if short in seen:
            continue
        h = os.path.join(AVRDIR, header_for(full))
        if not os.path.exists(h):
            continue
        nbytes, defs, bits, hsig = parse_header(h)
        if not bits:
            continue
        if psig and all(x is not None for x in hsig) and hsig != psig:
            mism += 1
        seen.add(short)
        key = (nbytes, tuple(defs), tuple((n, by, bit) for (n, by, bit, _) in bits))
        if key not in keymap:
            keymap[key] = len(layouts); layouts.append((nbytes, defs, bits))
        name2li.append((short, keymap[key]))

    out = ['/* GENERATED by tools/gen_fuse_table.py from avr-libc device headers (iomXX.h).',
           ' * Do not edit by hand. Per-part AVR fuse bit names/positions/defaults. */',
           '#pragma once', '#include <stdint.h>', '',
           'typedef struct { const char* name; uint8_t byte; uint8_t bit; const char* desc; } FuseBit;',
           'typedef struct { uint8_t nbytes; uint8_t deflt[3]; const FuseBit* bits; uint8_t nbits; } FuseLayout;', '']
    for i, (nbytes, defs, bits) in enumerate(layouts):
        out.append(f'static const FuseBit fb_{i}[] = {{')
        for (n, by, bit, desc) in bits:
            out.append(f'  {{"{n}",{by},{bit},"{esc(desc)}"}},')
        out.append('};')
    out.append('static const FuseLayout fuse_layouts[] = {')
    for i, (nbytes, defs, bits) in enumerate(layouts):
        out.append(f'  {{{nbytes},{{0x{defs[0]:02X},0x{defs[1]:02X},0x{defs[2]:02X}}},fb_{i},{len(bits)}}},')
    out.append('};')
    out.append('static const struct { const char* name; uint8_t layout; } fuse_by_name[] = {')
    for nm, li in name2li:
        out.append(f'  {{"{nm}",{li}}},')
    out.append('};')
    out.append(f'static const int fuse_by_name_n = {len(name2li)};')
    open(OUT_H, "w").write("\n".join(out) + "\n")
    print(f"fuse_table.h: {len(name2li)} Teile, {len(layouts)} eindeutige Layouts, {mism} Sig-Hinweise")


if __name__ == "__main__":
    main()
