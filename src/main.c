/* ftdude - ein Binary, viele -c Programmer (avrdude-Stil) fuer den FTDI-Zoo.
 * -c waehlt Programmer+Transport, -p das Teil, -U flash:w/r/v:datei:i die Aktion. */
#include "prog.h"
#include "spi.h"
#include "common/part.h"
#include "common/cli.h"
#include "common/flash.h"
#include "common/fuse.h"
#include "common/ihex.h"
#include "common/led.h"
#include "common/json.h"
#include "ftdi/ftdi.h"
#include "verbose.h"
int ftdude_verbose = 0;
int ftdude_dryrun = 0;
int ftdude_quiet = 0;
int ftdude_json = 0;
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define FTDUDE_VERSION "1.8.0-alpha.11"

void mpsse_spi_bind(SpiXport*);
void bitbang_spi_bind(SpiXport*);
void ft4222_spi_bind(SpiXport*);
void avr_isp_bind(Programmer*, SpiXport*);
void lgt_bind(Programmer*);
void lgtfast_bind(Programmer*);
void lgt_set_crack(int);
void lgt232r_bind(Programmer*);
void lgt4222_bind(Programmer*);

typedef struct { const char* c; int lgt; void (*xbind)(SpiXport*); void (*pbind)(Programmer*); const char* desc; } Reg;
static const Reg REGS[] = {
    {"mpsse",   0, mpsse_spi_bind,   0, "AVR-ISP via MPSSE-SPI (FT2232H/C232HD/FT232H)"},
    {"c232hd",  0, mpsse_spi_bind,   0, "= mpsse"},
    {"ft2232",  0, mpsse_spi_bind,   0, "= mpsse"},
    {"ft4232",  0, mpsse_spi_bind,   0, "= mpsse (FT4232H/HA: channel A; use -P for B)"},
    {"ft2232d", 0, mpsse_spi_bind,   0, "= mpsse (FT2232C/D, 12 MHz base clock)"},
    {"bitbang", 0, bitbang_spi_bind, 0, "AVR-ISP via Sync-Bitbang (FT232R/UM232R)"},
    {"um232r",  0, bitbang_spi_bind, 0, "= bitbang"},
    {"ft232r",  0, bitbang_spi_bind, 0, "= bitbang"},
    {"ft245r",  0, bitbang_spi_bind, 0, "= bitbang (D0..D3 instead of TXD/RXD/RTS/CTS)"},
    {"ft4222",  0, ft4222_spi_bind,  0, "AVR-ISP via FT4222 HW-SPI"},
    {"lgt",     1, 0, lgt_bind,      "LGT8F328P via proprietary SWD (MPSSE-GPIO, C232HD)"},
    {"c232hd_lgt", 1, 0, lgt_bind,   "= lgt"},
    {"lgtfast", 1, 0, lgtfast_bind,  "= lgt but MPSSE shift-reads (fast verify; SWD on AD1+AD2, RESET on AD3)"},
    {"lgt232r", 1, 0, lgt232r_bind,  "LGT8F328P via SWD on FT232R sync-bitbang (verify slow)"},
    {"lgt4222", 1, 0, lgt4222_bind,  "LGT8F328P via SWD on FT4222 GPIO (VERY slow -- novelty)"},
};

/* Eingabedatei laden; Format bei 'a'/keins aus dem Inhalt erraten. */
static long load_input(char fmt, const char* path, uint8_t* img, uint32_t cap) {
    char ef = (fmt == 0 || fmt == 'a') ? fmt_sniff(path) : fmt;
    if(ef == 'r') return bin_load(path, img, cap);
    if(ef == 's') return srec_load(path, img, cap);
    if(ef == 'e') return elf_load(path, img, cap);
    return ihex_load(path, img, cap);
}

static void usage(void) {
    fprintf(stderr, "ftdude v" FTDUDE_VERSION " - FTDI/LGT multi-transport AVR flasher\n"
           "usage: ftdude [-c <prog>] -p <part> [-P <sel>] [--sck <kHz>] [-F] -U {flash|eeprom}:{w|r|v}:file:i\n\n");
    fprintf(stderr, "without -c: auto-detect (used when exactly one FTDI is connected)\n\n");
    fprintf(stderr, "commands:\n"
           "  --flash <file>       write flash (auto-verify)\n"
           "  --verify <file>      verify flash against file\n"
           "  --dump <file>        read flash -> Intel HEX file\n"
           "  --flash-bin <file>   write flash from RAW BINARY (= -U flash:w:file:r)\n"
           "  --dump-bin <file>    read flash -> RAW BINARY file (= -U flash:r:file:r)\n"
           "  --flash-srec <file>  write flash from Motorola S-record (= -U flash:w:file:s)\n"
           "  --dump-srec <file>   read flash -> Motorola S-record file (= -U flash:r:file:s)\n"
           "  --flash-elf <file>   write flash from an ELF (avr-gcc output; input only)\n"
           "  --eeprom <file>      write EEPROM (auto-verify, no chip erase)  [AVR-ISP only]\n"
           "  --eeprom-dump <file> read EEPROM -> Intel HEX file             [AVR-ISP only]\n"
           "  --eeprom-verify <f>  verify EEPROM against file                [AVR-ISP only]\n"
           "  --erase              chip erase only\n"
           "  --id                 read + report signature (LGT: also SWDID + GUID) (default if no action)\n"
           "  --crack              LGT only: break read-protection to read a locked chip\n"
           "                       (ERASES the first 1 KB / 0x000-0x3FF; the rest becomes readable)\n"
           "  --fuses              read lfuse/hfuse/efuse/lock            [AVR only]\n"
           "  --lfuse/--hfuse/--efuse/--lock <v>   write a fuse (e.g. --lfuse 0xE2) [AVR only]\n"
           "  --fuses-set NAME=0|1 ...   set fuse bits by name (e.g. EESAVE=0 SPIEN=0) [AVR only]\n"
           "  --no-verify          skip the auto-verify after --flash\n"
           "  --progress           show a progress bar during flash/read/verify\n"
           "  -D                   no auto chip-erase before flash write (avrdude-style)\n"
           "  -n                   dry run -- do not actually write anything\n"
           "  -q                   quiet -- suppress progress/status (errors still shown)\n"
           "  -B <clock>           ISP bit clock, e.g. 125kHz / 1MHz (alias for --sck)\n"
           "  --led <pin>          status LED on a free pin: 4-7/ad4-ad7 (MPSSE ADBUS), ac0-ac7 (MPSSE ACBUS,\n"
           "                       H-series high byte), d4-d7 (FT232R bitbang), g0-g3 (FT4222 GPIO),\n"
           "                       c0-c3 (FT232R CBUS, experimental -- FT_Prog: pin to I/O MODE); phase patterns, see README\n"
           "  --json               machine-readable NDJSON results on stdout (human log stays on stderr)\n"
           "  -p ?  /  -c ?        list all parts / all programmers\n"
           "  -v, --verbose        protocol debug; -vv or --trace: raw transport byte trace\n"
           "  --version            print version and exit\n"
           "  -U {flash|eeprom|lfuse|hfuse|efuse|lock|signature}:{w|r|v}:file:fmt  avrdude-style\n"
           "       fmt: a=auto (default), i=Intel-HEX, r=raw binary, s=Motorola S-record, e=ELF (input only); output defaults to i; fuse/sig h/d/b/o; m=immediate\n"
           "       fuses e.g.: -U hfuse:r:-:h (read -> stdout, hex) / -U hfuse:w:0xC1:m (write)\n"
           "  (combine several ops, e.g. --flash fw.hex --eeprom ee.hex; run in order)\n\n");
    fprintf(stderr, "programmers (-c):\n");
    for(unsigned i = 0; i < sizeof(REGS)/sizeof(REGS[0]); i++)
        fprintf(stderr, "  %-11s %s\n", REGS[i].c, REGS[i].desc);
    fprintf(stderr, "\nparts (-p): ~199 AVR types -- run 'ftdude -p ?' to list them\n");
}

/* Bruecke Flash-Schicht -> LED-Muster: Phasenwerte sind identisch definiert
 * (FLASH_PH_* == LED_PH_*), Pulse werden 1:1 durchgereicht. */
static void led_flash_hook(int phase, int pulse) { if(pulse) led_pulse(); else led_phase(phase); }

/* Naechsten Argumentwert holen; Fehler, wenn er fehlt oder wie eine Option mit '-' beginnt. */
static const char* need_val(int argc, char** argv, int* i, const char* opt) {
    if(*i + 1 >= argc || argv[*i + 1][0] == '-') {
        fprintf(stderr, "ftdude: option %s requires a value\n", opt);
        return 0;
    }
    return argv[++*i];
}

/* Eine Speicheroperation an die Liste anhaengen (mehrere -U/--flash/--eeprom pro Aufruf). */
static int mem_add(MemSpec* mems, int* nmem, int cap, MemOp op, MemKind kind, char fmt, const char* file) {
    if(*nmem >= cap) { fprintf(stderr, "ftdude: too many memory operations (max %d)\n", cap); return -1; }
    mems[*nmem].op = op; mems[*nmem].kind = kind; mems[*nmem].fmt = fmt;
    snprintf(mems[*nmem].file, sizeof(mems[*nmem].file), "%s", file);
    (*nmem)++;
    return 0;
}

/* Ein Byte im Format i/h/d/b/o ausgeben (ohne Zeilenumbruch). */
static void fmt_one(FILE* f, char fmt, uint8_t val) {
    switch(fmt) {
        case 'd': fprintf(f, "%u", val); break;
        case 'o': fprintf(f, "0%o", val); break;
        case 'b': { char s[9]; for(int i = 0; i < 8; i++) s[i] = (val & (0x80u >> i)) ? '1' : '0'; s[8] = 0; fprintf(f, "0b%s", s); } break;
        default:  fprintf(f, "0x%02X", val); break;   /* h/i/leer */
    }
}

/* Einzelnen Fuse/Lock-Byte-Wert ausgeben (Datei oder '-'=stdout). */
static void fuse_out(const char* file, char fmt, uint8_t val) {
    FILE* f = strcmp(file, "-") ? fopen(file, "w") : stdout;
    if(!f) { fprintf(stderr, "ftdude: cannot open '%s'\n", file); return; }
    fmt_one(f, fmt, val); fprintf(f, "\n");
    if(f != stdout) fclose(f);
}

/* Signatur (3 Bytes) ausgeben, im Format getrennt. */
static void sig_out(const char* file, char fmt, const uint8_t sig[3]) {
    FILE* f = strcmp(file, "-") ? fopen(file, "w") : stdout;
    if(!f) { fprintf(stderr, "ftdude: cannot open '%s'\n", file); return; }
    for(int b = 0; b < 3; b++) { fmt_one(f, fmt, sig[b]); fprintf(f, b < 2 ? " " : "\n"); }
    if(f != stdout) fclose(f);
}

/* -U lfuse|hfuse|efuse|lock : r/w/v.  Schreiben nimmt den Wert 'immediate' aus dem file-Feld
 * (z.B. -U hfuse:w:0xC1:m). Rueckgabe: 0=ok, 1=Fehler. */
/* ---- JSON-Ausgabe (nur bei --json; NDJSON auf stdout) ---- */
static void j_flash(const char* action, const char* mem, const char* file, long bytes, int verified, int ok) {
    fputs("{\"event\":\"flash\",\"action\":", stdout); json_str(stdout, action);
    fputs(",\"memory\":", stdout); json_str(stdout, mem);
    fputs(",\"file\":", stdout); json_str(stdout, file);
    if(bytes >= 0) fprintf(stdout, ",\"bytes\":%ld", bytes);
    if(verified >= 0) fprintf(stdout, ",\"verified\":%s", verified ? "true" : "false");
    fprintf(stdout, ",\"result\":\"%s\"}\n", ok ? "ok" : "error"); fflush(stdout);
}
static void j_sig(const uint8_t sig[3], const char* part, int lgt) {
    fprintf(stdout, "{\"event\":\"signature\",\"signature\":\"%02x%02x%02x\"", sig[0], sig[1], sig[2]);
    if(part) { fputs(",\"part\":", stdout); json_str(stdout, part); } else fputs(",\"part\":null", stdout);
    if(lgt) fputs(",\"family\":\"lgt\"", stdout);
    fputs(",\"result\":\"ok\"}\n", stdout); fflush(stdout);
}
static void j_fuse(const char* name, const char* action, int value, int ok) {
    fputs("{\"event\":\"fuse\",\"name\":", stdout); json_str(stdout, name);
    fputs(",\"action\":", stdout); json_str(stdout, action);
    if(value >= 0) fprintf(stdout, ",\"value\":%d,\"hex\":\"0x%02X\"", value, value);
    fprintf(stdout, ",\"result\":\"%s\"}\n", ok ? "ok" : "error"); fflush(stdout);
}
static void j_event(const char* event, int ok) {
    fprintf(stdout, "{\"event\":\"%s\",\"result\":\"%s\"}\n", event, ok ? "ok" : "error"); fflush(stdout);
}

static int fuse_op(Programmer* pg, const char* c, const MemSpec* m) {
    static const char* nm[4] = {"lfuse", "hfuse", "efuse", "lock"};
    static const char  wc[4] = {'l', 'h', 'e', 'k'};
    int idx = (m->kind == MEM_LFUSE) ? 0 : (m->kind == MEM_HFUSE) ? 1 : (m->kind == MEM_EFUSE) ? 2 : 3;
    if(m->op == OP_READ || m->op == OP_VERIFY) {
        if(!pg->read_fuses) { fprintf(stderr, "ftdude: fuses not supported on -c %s\n", c); return 1; }
        uint8_t fz[4];
        if(pg->enter(pg) != 0) { fprintf(stderr, "ftdude: entering programming mode failed\n"); return 1; }
        pg->read_fuses(pg, fz); pg->leave(pg);
        if(m->op == OP_READ) { if(!ftdude_json || strcmp(m->file,"-")) fuse_out(m->file, m->fmt, fz[idx]); if(ftdude_json) j_fuse(nm[idx], "read", fz[idx], 1); return 0; }
        uint8_t want = (uint8_t)strtol(m->file, 0, 0);
        if(fz[idx] == want) { fprintf(stderr, "OK: %s = 0x%02X\n", nm[idx], fz[idx]); if(ftdude_json) j_fuse(nm[idx], "verify", fz[idx], 1); return 0; }
        fprintf(stderr, "ftdude: %s mismatch: read 0x%02X, expected 0x%02X\n", nm[idx], fz[idx], want);
        if(ftdude_json) j_fuse(nm[idx], "verify", fz[idx], 0);
        return 1;
    }
    if(!pg->write_fuse) { fprintf(stderr, "ftdude: fuse write not supported on -c %s\n", c); return 1; }
    uint8_t val = (uint8_t)strtol(m->file, 0, 0);           /* Wert steht im file-Feld */
    if(ftdude_dryrun) { fprintf(stderr, "[dry-run] would write %s = 0x%02X\n", nm[idx], val); return 0; }
    if(pg->enter(pg) != 0) { fprintf(stderr, "ftdude: entering programming mode failed\n"); return 1; }
    fprintf(stderr, "Writing %s = 0x%02X\n", nm[idx], val);
    pg->write_fuse(pg, wc[idx], val); pg->leave(pg);
    fprintf(stderr, "OK: %s written\n", nm[idx]);
    if(ftdude_json) j_fuse(nm[idx], "write", val, 1);
    return 0;
}

/* --fuses-set NAME=VAL ...: aktuelle Fuses lesen, benannte Bits setzen (read-modify-write),
 * nur geaenderte Bytes schreiben, verifizieren. Mit Signatur-Sicherheitspruefung. */
static int fuse_set_apply(Programmer* pg, const char* c, const Part* part0, int p_given, int force,
                          const char** fset, int nfset) {
    if(!pg->read_fuses || !pg->write_fuse) { fprintf(stderr, "ftdude: fuses not supported on -c %s\n", c); return 1; }
    if(pg->enter(pg) != 0) { fprintf(stderr, "ftdude: entering programming mode failed\n"); return 1; }
    uint8_t sig[3]; pg->read_sig(pg, sig);
    const Part* part = part0;
    if(!p_given) {
        const Part* d = part_find_sig(sig);
        if(!d) { fprintf(stderr, "ftdude: cannot identify part from signature %02X %02X %02X -- specify -p\n", sig[0], sig[1], sig[2]); pg->leave(pg); return 1; }
        part = d;
    } else if(memcmp(sig, part->sig, 3) != 0 && !force) {
        fprintf(stderr, "ftdude: signature mismatch (%s = %02X %02X %02X, read %02X %02X %02X) -- use -F to override\n",
                part->name, part->sig[0], part->sig[1], part->sig[2], sig[0], sig[1], sig[2]);
        pg->leave(pg); return 1;
    }
    static const char* bn[4] = {"lfuse", "hfuse", "efuse", "lock"};
    static const char  wc[4] = {'l', 'h', 'e', 'k'};
    uint8_t fz[4], orig[4];
    pg->read_fuses(pg, fz);
    memcpy(orig, fz, 4);
    fprintf(stderr, "Part %s, current: lfuse=0x%02X hfuse=0x%02X efuse=0x%02X\n", part->name, fz[0], fz[1], fz[2]);
    for(int k = 0; k < nfset; k++) {
        const char* eq = strchr(fset[k], '=');
        if(!eq || eq == fset[k] || (eq[1] != '0' && eq[1] != '1') || eq[2] != '\0') {
            fprintf(stderr, "ftdude: bad assignment '%s' (need NAME=0 or NAME=1, no spaces)\n", fset[k]); pg->leave(pg); return 1;
        }
        char name[32]; size_t nl = (size_t)(eq - fset[k]); if(nl >= sizeof(name)) nl = sizeof(name) - 1;
        memcpy(name, fset[k], nl); name[nl] = 0;
        int val = eq[1] - '0', byte, bit;
        if(fuse_find_bit(part->name, name, &byte, &bit) != 0) {
            fprintf(stderr, "ftdude: unknown fuse bit '%s' for %s (run --fuses to see the names)\n", name, part->name); pg->leave(pg); return 1;
        }
        if(val) fz[byte] |= (uint8_t)(1u << bit);
        else    fz[byte] &= (uint8_t)~(1u << bit);
        fprintf(stderr, "  %-9s = %d   (%s bit %d)\n", name, val, bn[byte], bit);
    }
    if(ftdude_dryrun) {
        for(int b = 0; b < 4; b++) if(fz[b] != orig[b]) fprintf(stderr, "[dry-run] would write %s: 0x%02X -> 0x%02X\n", bn[b], orig[b], fz[b]);
        pg->leave(pg); return 0;
    }
    int wrote = 0;
    for(int b = 0; b < 4; b++) if(fz[b] != orig[b]) {
        fprintf(stderr, "Writing %s: 0x%02X -> 0x%02X\n", bn[b], orig[b], fz[b]);
        pg->write_fuse(pg, wc[b], fz[b]); wrote++;
    }
    if(!wrote) { fprintf(stderr, "No change -- fuses already as requested.\n"); pg->leave(pg); return 0; }
    uint8_t rb[4]; pg->read_fuses(pg, rb); pg->leave(pg);
    int bad = 0;
    for(int b = 0; b < 4; b++) if(fz[b] != orig[b] && rb[b] != fz[b]) {
        fprintf(stderr, "ftdude: %s verify failed: wrote 0x%02X, read 0x%02X\n", bn[b], fz[b], rb[b]); bad = 1;
    }
    if(!bad) fprintf(stderr, "OK: fuses updated and verified.\n");
    return bad;
}

/* avrdude -B: Zahl mit Einheit (kHz/MHz/Hz) = Frequenz; nackte Zahl = Periode in us. -> Hz */
static int parse_bitclock(const char* s) {
    double v = atof(s);
    const char* p = s; while(*p && (*p == '.' || (*p >= '0' && *p <= '9'))) p++;
    while(*p == ' ') p++;
    char u = *p;
    if(u == 'k' || u == 'K') return (int)(v * 1000.0);
    if(u == 'm' || u == 'M') return (int)(v * 1000000.0);
    if(u == 'h' || u == 'H') return (int)v;
    return v > 0 ? (int)(1000000.0 / v) : 0;   /* nackt = us-Periode */
}

int main(int argc, char** argv) {
    const char* c = 0; const char* p = "m328p"; const char* port = "";
    int sck = 0, force = 0, do_id = 0, do_erase = 0, do_crack = 0, do_fuses = 0, p_given = 0, no_verify = 0, progress = 0; MemSpec mems[8]; int nmem = 0; const char* fset[32]; int nfset = 0; int no_erase = 0;
    static uint8_t img[65536];
    char autoport[16];
    int fuse_l = -1, fuse_h = -1, fuse_e = -1, fuse_k = -1;   /* -1 = nicht schreiben */

    if(argc < 2) { usage(); return 2; }
    for(int i = 1; i < argc; i++) {
        char* a = argv[i]; const char* v;
        if(!strncmp(a, "-c", 2)) { if(a[2]) c = a + 2; else { if(!(v = need_val(argc, argv, &i, "-c"))) return 2; c = v; } }
        else if(!strncmp(a, "-p", 2)) { if(a[2]) p = a + 2; else { if(!(v = need_val(argc, argv, &i, "-p"))) return 2; p = v; } p_given = 1; }
        else if(!strncmp(a, "-P", 2)) { if(a[2]) port = a + 2; else { if(!(v = need_val(argc, argv, &i, "-P"))) return 2; port = v; } }
        else if(!strncmp(a, "-U", 2)) { const char* s = a[2] ? a + 2 : need_val(argc, argv, &i, "-U"); MemSpec t; if(!s || cli_parse_memspec(s, &t) || mem_add(mems, &nmem, 8, t.op, t.kind, t.fmt, t.file)) return 2; }
        else if(!strcmp(a, "--flash"))  { if(!(v = need_val(argc, argv, &i, "--flash")))  return 2; if(mem_add(mems, &nmem, 8, OP_WRITE,  MEM_FLASH,  0, v)) return 2; }
        else if(!strcmp(a, "--verify")) { if(!(v = need_val(argc, argv, &i, "--verify"))) return 2; if(mem_add(mems, &nmem, 8, OP_VERIFY, MEM_FLASH,  0, v)) return 2; }
        else if(!strcmp(a, "--dump"))   { if(!(v = need_val(argc, argv, &i, "--dump")))   return 2; if(mem_add(mems, &nmem, 8, OP_READ,   MEM_FLASH,  0, v)) return 2; }
        else if(!strcmp(a, "--flash-bin")) { if(!(v = need_val(argc, argv, &i, "--flash-bin"))) return 2; if(mem_add(mems, &nmem, 8, OP_WRITE, MEM_FLASH, 'r', v)) return 2; }
        else if(!strcmp(a, "--dump-bin"))  { if(!(v = need_val(argc, argv, &i, "--dump-bin")))  return 2; if(mem_add(mems, &nmem, 8, OP_READ,  MEM_FLASH, 'r', v)) return 2; }
        else if(!strcmp(a, "--flash-srec")) { if(!(v = need_val(argc, argv, &i, "--flash-srec"))) return 2; if(mem_add(mems, &nmem, 8, OP_WRITE, MEM_FLASH, 's', v)) return 2; }
        else if(!strcmp(a, "--dump-srec"))  { if(!(v = need_val(argc, argv, &i, "--dump-srec")))  return 2; if(mem_add(mems, &nmem, 8, OP_READ,  MEM_FLASH, 's', v)) return 2; }
        else if(!strcmp(a, "--flash-elf"))  { if(!(v = need_val(argc, argv, &i, "--flash-elf")))  return 2; if(mem_add(mems, &nmem, 8, OP_WRITE, MEM_FLASH, 'e', v)) return 2; }
        else if(!strcmp(a, "--eeprom"))        { if(!(v = need_val(argc, argv, &i, "--eeprom")))        return 2; if(mem_add(mems, &nmem, 8, OP_WRITE,  MEM_EEPROM, 0, v)) return 2; }
        else if(!strcmp(a, "--eeprom-dump"))   { if(!(v = need_val(argc, argv, &i, "--eeprom-dump")))   return 2; if(mem_add(mems, &nmem, 8, OP_READ,   MEM_EEPROM, 0, v)) return 2; }
        else if(!strcmp(a, "--eeprom-verify")) { if(!(v = need_val(argc, argv, &i, "--eeprom-verify"))) return 2; if(mem_add(mems, &nmem, 8, OP_VERIFY, MEM_EEPROM, 0, v)) return 2; }
        else if(!strcmp(a, "--id") || !strcmp(a, "--sig")) do_id = 1;
        else if(!strcmp(a, "--crack")) do_crack = 1;
        else if(!strcmp(a, "--erase") || !strcmp(a, "-e")) do_erase = 1;
        else if(!strcmp(a, "--fuses")) do_fuses = 1;
        else if(!strcmp(a, "--fuses-set")) {
            while(i + 1 < argc && argv[i+1][0] != '-') {
                if(nfset >= 32) { fprintf(stderr, "ftdude: too many fuse assignments (max 32)\n"); return 2; }
                fset[nfset++] = argv[++i];
            }
            if(nfset == 0) { fprintf(stderr, "ftdude: --fuses-set needs NAME=VALUE, e.g. --fuses-set EESAVE=0 SPIEN=0\n"); return 2; }
        }
        else if(!strcmp(a, "--lfuse")) { if(!(v = need_val(argc, argv, &i, "--lfuse"))) return 2; fuse_l = (int)strtol(v, 0, 0); }
        else if(!strcmp(a, "--hfuse")) { if(!(v = need_val(argc, argv, &i, "--hfuse"))) return 2; fuse_h = (int)strtol(v, 0, 0); }
        else if(!strcmp(a, "--efuse")) { if(!(v = need_val(argc, argv, &i, "--efuse"))) return 2; fuse_e = (int)strtol(v, 0, 0); }
        else if(!strcmp(a, "--lock"))  { if(!(v = need_val(argc, argv, &i, "--lock")))  return 2; fuse_k = (int)strtol(v, 0, 0); }
        else if(!strcmp(a, "--sck")) { if(!(v = need_val(argc, argv, &i, "--sck"))) return 2; sck = atoi(v) * 1000; }
        else if(!strcmp(a, "--led")) { if(!(v = need_val(argc, argv, &i, "--led"))) return 2; if(led_parse(v)) return 2; }
        else if(!strcmp(a, "-B")) { if(!(v = need_val(argc, argv, &i, "-B"))) return 2; sck = parse_bitclock(v); }
        else if(!strncmp(a, "-b", 2)) { if(!a[2]) { if(!(v = need_val(argc, argv, &i, "-b"))) return 2; } }   /* baud: n/a fuer SPI/SWD, geschluckt */
        else if(!strcmp(a, "-D")) no_erase = 1;
        else if(!strcmp(a, "-n")) ftdude_dryrun = 1;
        else if(!strcmp(a, "-q")) ftdude_quiet = 1;
        else if(!strcmp(a, "--json")) ftdude_json = 1;
        else if(!strcmp(a, "-F")) force = 1;
        else if(!strcmp(a, "--no-verify") || !strcmp(a, "-V")) no_verify = 1;
        else if(!strcmp(a, "--progress")) progress = 1;
        else if(!strcmp(a, "--verbose")) ftdude_verbose++;
        else if(!strcmp(a, "--trace")) { if(ftdude_verbose < 2) ftdude_verbose = 2; }
        else if(a[0] == '-' && a[1] == 'v' && strspn(a + 1, "v") == strlen(a + 1))
            ftdude_verbose += (int)strlen(a + 1);   /* -v, -vv, -vvv, ... (avrdude-Gewohnheit) */
        else if(!strcmp(a, "--version")) { printf("ftdude v" FTDUDE_VERSION "\n"); return 0; }
        else if(!strcmp(a, "--list") || !strcmp(a, "-h") || !strcmp(a, "--help")) { usage(); return 0; }
        else { fprintf(stderr, "ftdude: unknown option '%s' (try -h)\n", a); return 2; }
    }
    if(!strcmp(p, "?")) { part_print_list(); return 0; }
    if(c && !strcmp(c, "?")) { fprintf(stderr, "programmers (-c):\n"); for(unsigned i = 0; i < sizeof(REGS)/sizeof(REGS[0]); i++) fprintf(stderr, "  %-11s %s\n", REGS[i].c, REGS[i].desc); return 0; }
    int wr_fuse = (fuse_l >= 0 || fuse_h >= 0 || fuse_e >= 0 || fuse_k >= 0);
    /* keine Aktion angegeben -> ID-Check (wie avrdude ohne -U) */
    if(nmem == 0 && !do_erase && !do_crack && !do_id && !do_fuses && !wr_fuse && nfset == 0) do_id = 1;

    if(ftdude_quiet) progress = 0;
    if(ftdude_json) progress = 0;   /* Progress kommt als JSON auf stdout */
    if(!ftdude_quiet) fprintf(stderr, "ftdude v" FTDUDE_VERSION "\n");
    flash_set_progress(progress);
    if(led_enabled()) flash_set_led(led_flash_hook);

    /* Autodetect: kein -c -> genau ein FTDI erwarten und Transport aus dem Typ waehlen. */
    if(!c) {
        FtdiDev devs[8];
        int n = ftdi_list(devs, 8);
        if(n < 0) { fprintf(stderr, "ftdude: FTDI enumeration failed (driver installed?)\n"); return 1; }
        if(n == 0) { fprintf(stderr, "ftdude: no FTDI device found\n"); return 1; }
        if(n > 1) {
            fprintf(stderr, "ftdude: %d FTDI devices found -- select with -c and/or -P <index>:\n", n);
            for(int i = 0; i < n; i++)
                fprintf(stderr, "  index %d: %-8s '%s' (SN '%s')\n",
                        devs[i].index, ftdi_type_name(devs[i].type), devs[i].desc, devs[i].serial);
            return 2;
        }
        c = ftdi_default_prog(devs[0].type);
        if(!c) { fprintf(stderr, "ftdude: FTDI '%s' not supported for flashing\n", ftdi_type_name(devs[0].type)); return 2; }
        if(!*port) { snprintf(autoport, sizeof(autoport), "%d", devs[0].index); port = autoport; }
        fprintf(stderr, "auto-detected: %s at index %d -> -c %s\n", ftdi_type_name(devs[0].type), devs[0].index, c);
        if(!strcmp(c, "mpsse")) fprintf(stderr, "  (assuming AVR-ISP; for an LGT8F328P on this chip use -c lgt)\n");
    }

    const Reg* reg = 0;
    for(unsigned i = 0; i < sizeof(REGS)/sizeof(REGS[0]); i++) if(!strcmp(REGS[i].c, c)) { reg = &REGS[i]; break; }
    if(!reg) { fprintf(stderr, "ftdude: unknown programmer '%s' (try --list)\n", c); return 2; }

    const Part* part = part_find(p);
    if(!part) { fprintf(stderr, "ftdude: unknown part '%s'\n", p); return 2; }

    Programmer pg = {0}; SpiXport xport;
    if(reg->lgt) {
        reg->pbind(&pg);
        int has_write = do_erase || wr_fuse || (nfset > 0);
        int has_read  = 0;
        for(int i = 0; i < nmem; i++) {
            if(mems[i].op == OP_WRITE)                       has_write = 1;
            if(mems[i].op == OP_READ || mems[i].op == OP_VERIFY) has_read = 1;
        }
        /* Lesen eines gesperrten LGT geht nur per crack() = 1. KB weg. Gate: --crack oder -F. */
        if(has_read && !has_write) {
            if(!(do_crack || force)) {
                fprintf(stderr,
                    "ftdude: reading a locked LGT8F328P requires breaking the read protection,\n"
                    "        which ERASES the first 1 KB (0x000-0x3FF). The chip re-locks on every\n"
                    "        reset, so a non-destructive dump is not possible. Re-run with --crack\n"
                    "        (or -F) to erase the first page and recover 0x400.. anyway.\n");
                pg.close(&pg); return 2;
            }
            fprintf(stderr, "WARNING: breaking read protection -- erasing the first 1 KB (0x000-0x3FF); recovering 0x400..\n");
            lgt_set_crack(1);                                /* crack statt Voll-Erase */
        }
    }
    else { reg->xbind(&xport); avr_isp_bind(&pg, &xport); }

    if(pg.open(&pg, port, sck) != 0) return 1;

    int rc = 0;

    /* Fuses schreiben (eigene Session; laeuft ggf. VOR einem Flash im selben Aufruf). */
    if(wr_fuse) {
        if(!pg.write_fuse) fprintf(stderr, "ftdude: fuses not supported on -c %s\n", c);
        else if(ftdude_dryrun) {
            if(fuse_l >= 0) fprintf(stderr, "[dry-run] would write lfuse = 0x%02X\n", fuse_l);
            if(fuse_h >= 0) fprintf(stderr, "[dry-run] would write hfuse = 0x%02X\n", fuse_h);
            if(fuse_e >= 0) fprintf(stderr, "[dry-run] would write efuse = 0x%02X\n", fuse_e);
            if(fuse_k >= 0) fprintf(stderr, "[dry-run] would write lock  = 0x%02X\n", fuse_k);
        }
        else {
            if(pg.enter(&pg) != 0) { fprintf(stderr, "ftdude: entering programming mode failed\n"); pg.close(&pg); return 1; }
            if(fuse_l >= 0) { fprintf(stderr, "Writing lfuse = 0x%02X\n", fuse_l); pg.write_fuse(&pg, 'l', (uint8_t)fuse_l); }
            if(fuse_h >= 0) { fprintf(stderr, "Writing hfuse = 0x%02X\n", fuse_h); pg.write_fuse(&pg, 'h', (uint8_t)fuse_h); }
            if(fuse_e >= 0) { fprintf(stderr, "Writing efuse = 0x%02X\n", fuse_e); pg.write_fuse(&pg, 'e', (uint8_t)fuse_e); }
            if(fuse_k >= 0) { fprintf(stderr, "Writing lock  = 0x%02X\n", fuse_k); pg.write_fuse(&pg, 'k', (uint8_t)fuse_k); }
            pg.leave(&pg); fprintf(stderr, "OK: fuses written\n");
        }
    }
    /* Fuses per Name setzen (read-modify-write). */
    if(nfset > 0) rc = fuse_set_apply(&pg, c, part, p_given, force, fset, nfset);

    /* Fuses lesen. */
    if(do_fuses) {
        if(!pg.read_fuses) fprintf(stderr, "ftdude: fuses not supported on -c %s\n", c);
        else {
            uint8_t fz[4], sig[3]; const Part* fp = part;
            if(pg.enter(&pg) != 0) { fprintf(stderr, "ftdude: no target / not in ISP\n"); pg.close(&pg); return 1; }
            pg.read_sig(&pg, sig);
            if(!p_given) { const Part* d = part_find_sig(sig); if(d) fp = d; }   /* Decode-Teil aus Signatur */
            pg.read_fuses(&pg, fz); pg.leave(&pg);
            fprintf(stderr, "Fuses (%s): lfuse=0x%02X hfuse=0x%02X efuse=0x%02X lock=0x%02X\n",
                   fp->name, fz[0], fz[1], fz[2], fz[3]);
            fuse_decode(fp->name, fz);
        }
    }

    /* Warnung: EEPROM-Write vor Flash-Write -- der Chip-Erase des Flash-Writes wischt das EEPROM wieder weg. */
    for(int a = 0; a < nmem; a++) if(mems[a].op == OP_WRITE && mems[a].kind == MEM_EEPROM)
        for(int b = a + 1; b < nmem; b++) if(mems[b].op == OP_WRITE && mems[b].kind == MEM_FLASH) {
            fprintf(stderr, "ftdude: WARNING: --eeprom before --flash -- the flash chip-erase will wipe the EEPROM you wrote; put --flash first\n");
            a = nmem; break;
        }

    if(do_crack) {                                   /* --crack: LGT-only, Leseschutz brechen (1. KB weg) */
        if(!reg->lgt) { fprintf(stderr, "ftdude: --crack applies to the LGT transports only (-c lgt*)\n"); pg.close(&pg); return 2; }
        lgt_set_crack(1);
        if(nmem == 0 && !do_erase && !wr_fuse && nfset == 0) {   /* alleinstehend: crack + Bestaetigung */
            if(ftdude_dryrun) fprintf(stderr, "[dry-run] would break read protection (erases the first 1 KB on LGT)\n");
            else {
                fprintf(stderr, "Breaking LGT read protection -- this ERASES the first 1 KB (0x000-0x3FF) ...\n");
                if(pg.enter(&pg) != 0) { fprintf(stderr, "ftdude: entering programming mode failed\n"); pg.close(&pg); return 1; }
                pg.leave(&pg);
                fprintf(stderr, "OK: first page erased, remainder readable this session (the chip re-locks on reset)\n");
                if(ftdude_json) j_event("crack", 1);
            }
        }
    }

    if(do_erase) {                                   /* --erase: nur Chip Erase (laeuft VOR den Mem-Ops) */
        if(ftdude_dryrun) fprintf(stderr, "[dry-run] would chip-erase\n");
        else {
            if(pg.enter(&pg) != 0) { fprintf(stderr, "ftdude: entering programming mode failed\n"); pg.close(&pg); return 1; }
            fprintf(stderr, "Chip erase ... (also clears EEPROM unless EESAVE fuse set)\n"); pg.chip_erase(&pg); pg.leave(&pg);
            fprintf(stderr, "OK: erased\n");
            if(ftdude_json) j_event("erase", 1);
        }
    }

    for(int mi = 0; mi < nmem && rc == 0; mi++) {    /* mehrere Operationen der Reihe nach (avrdude-Stil) */
        MemSpec* m = &mems[mi];
        if(m->kind == MEM_SIGNATURE) {                                    /* -U signature:r */
            if(m->op != OP_READ) { fprintf(stderr, "ftdude: signature is read-only\n"); rc = 1; }
            else if(pg.enter(&pg) != 0) { fprintf(stderr, "ftdude: entering programming mode failed\n"); rc = 1; }
            else { uint8_t sig[3]; pg.read_sig(&pg, sig); pg.leave(&pg); const Part* sp = part_find_sig(sig); if(!ftdude_json || strcmp(m->file,"-")) sig_out(m->file, m->fmt, sig); if(ftdude_json) j_sig(sig, sp ? sp->name : (const char*)0, reg->lgt); }
            continue;
        }
        if(m->kind >= MEM_LFUSE) { rc = fuse_op(&pg, c, m); continue; }   /* -U lfuse/hfuse/efuse/lock:r|w|v */
        if(m->op == OP_WRITE) {                      /* flash:w / eeprom:w */
            long len = load_input(m->fmt, m->file, img, sizeof(img));
            if(len < 0) { rc = 1; break; }
            fprintf(stderr, "Read %ld bytes from %s\n", len, m->file);
            if(m->kind == MEM_EEPROM) {
                if(!pg.write_eeprom) { fprintf(stderr, "ftdude: eeprom write not supported on -c %s%s\n", c, reg->lgt ? " (LGT emuliert EEPROM im Flash)" : ""); rc = 1; }
                else rc = eeprom_write(&pg, part, img, (uint32_t)len, !no_verify, !p_given);
                if(ftdude_json) j_flash("write", "eeprom", m->file, len, !no_verify, rc==0);
            } else {
                rc = flash_write(&pg, part, img, (uint32_t)len, !no_verify, force, !p_given, no_erase);   /* Verify per --no-verify abschaltbar */
                if(ftdude_json) j_flash("write", "flash", m->file, len, !no_verify, rc==0);
            }
        } else if(m->op == OP_READ) {                /* flash:r / eeprom:r */
            if(m->kind == MEM_EEPROM) {
                if(!pg.read_eeprom) { fprintf(stderr, "ftdude: eeprom read not supported on -c %s%s\n", c, reg->lgt ? " (LGT emuliert EEPROM im Flash)" : ""); rc = 1; }
                else {
                    memset(img, 0xFF, sizeof(img));
                    int nb = eeprom_read(&pg, part, img, !p_given);
                    if(nb < 0) rc = 1;
                    else { if(!ftdude_json || strcmp(m->file,"-")) (m->fmt == 'r' ? bin_save(m->file, img, (uint32_t)nb) : m->fmt == 's' ? srec_save(m->file, img, (uint32_t)nb) : ihex_save(m->file, img, (uint32_t)nb)); if(ftdude_json) j_flash("read", "eeprom", m->file, nb, -1, 1); else fprintf(stderr, "Wrote %s\n", m->file); }
                }
            } else {
                memset(img, 0xFF, sizeof(img));
                int nb = flash_read(&pg, part, img, !p_given);
                if(nb < 0) rc = 1;
                else { if(!ftdude_json || strcmp(m->file,"-")) (m->fmt == 'r' ? bin_save(m->file, img, (uint32_t)nb) : m->fmt == 's' ? srec_save(m->file, img, (uint32_t)nb) : ihex_save(m->file, img, (uint32_t)nb)); if(ftdude_json) j_flash("read", "flash", m->file, nb, -1, 1); else fprintf(stderr, "Wrote %s\n", m->file); }
            }
        } else if(m->op == OP_VERIFY) {              /* flash:v / eeprom:v */
            long len = load_input(m->fmt, m->file, img, sizeof(img));
            if(len < 0) { rc = 1; break; }
            fprintf(stderr, "Read %ld bytes from %s\n", len, m->file);
            if(m->kind == MEM_EEPROM) {
                if(!pg.read_eeprom) { fprintf(stderr, "ftdude: eeprom read not supported on -c %s\n", c); rc = 1; }
                else rc = eeprom_verify(&pg, part, img, (uint32_t)len, !p_given);
                if(ftdude_json) j_flash("verify", "eeprom", m->file, len, -1, rc==0);
            } else {
                rc = flash_verify(&pg, part, img, (uint32_t)len, !p_given);
                if(ftdude_json) j_flash("verify", "flash", m->file, len, -1, rc==0);
            }
        }
    }

    if(do_id) {                                      /* --id / Default: Signatur lesen + benennen */
        uint8_t sig[3]; int got;
        if(pg.detect) got = pg.detect(&pg, sig);     /* zerstoerungsfrei (LGT liest nur SWDID) */
        else { got = pg.enter(&pg); if(got == 0) { pg.read_sig(&pg, sig); pg.leave(&pg); } }
        if(got != 0) { fprintf(stderr, "ftdude: no target / not in ISP\n"); pg.close(&pg); return 1; }
        const Part* mp = part_find_sig(sig);
        fprintf(stderr, "Signature: %02X %02X %02X", sig[0], sig[1], sig[2]);
        if(reg->lgt) fprintf(stderr, "  -> %s\n", (sig[0] == 0x1E) ? "LGT detected (SWDID valid, non-destructive)" : "no LGT");
        else if(mp) fprintf(stderr, "  -> %s (%u KB flash)\n", mp->name, mp->flash / 1024u);
        else fprintf(stderr, "  -> unknown part\n");
        if(ftdude_json) j_sig(sig, mp ? mp->name : (const char*)0, reg->lgt);
    }
    pg.close(&pg);
    if(!ftdude_quiet) fprintf(stderr, "ftdude done.\n");
    if(ftdude_json) j_event("done", rc == 0);
    return rc ? 1 : 0;
}
