#define _POSIX_C_SOURCE 199309L
#include "flash.h"
#include "verbose.h"
#include "common/json.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <time.h>
static double now_s(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec + t.tv_nsec/1e9; }
#define TICK() now_s()
#endif
#ifdef _WIN32
static double qpc(void){ LARGE_INTEGER f,c; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&c); return (double)c.QuadPart/f.QuadPart; }
#define TICK() qpc()
#endif

static int page_empty(const uint8_t* p, int n){ for(int i=0;i<n;i++) if(p[i]!=0xFF) return 0; return 1; }

static void report(const char* what, uint32_t bytes, double secs) {
    if(ftdude_quiet) return;
    double bps = secs > 0.0 ? bytes / secs : 0.0;
    fprintf(stderr, "  %s: %u B in %.2f s (%.0f B/s)\n", what, bytes, secs, bps);
}

static int g_progress = 0;
void flash_set_progress(int on) { g_progress = on; }

/* set_led-Hook (siehe flash.h); 0 = aus. led_ev() meldet Phasenwechsel
 * (pulse=0) und Fortschritts-Chunks (pulse=1) an den Registrierten. */
static void (*g_led_hook)(int phase, int pulse) = 0;
void flash_set_led(void (*hook)(int phase, int pulse)) { g_led_hook = hook; }
static void led_ev(int ph, int pu) { if(g_led_hook) g_led_hook(ph, pu); }
/* Fortschrittsbalken auf stderr (in-place via \r); nur wenn --progress aktiv. */
static void prog_bar(const char* what, uint32_t done, uint32_t total) {
    if(ftdude_json) {
        int jp = total ? (int)((unsigned long long)done * 100 / total) : 100;
        fputs("{\"event\":\"progress\",\"phase\":", stdout); json_str(stdout, what);
        fprintf(stdout, ",\"done\":%u,\"total\":%u,\"pct\":%d}\n", done, total, jp); fflush(stdout);
    }
    if(!g_progress) return;
    const int W = 24;
    int fill = total ? (int)((unsigned long long)done * W / total) : W;
    int pct  = total ? (int)((unsigned long long)done * 100 / total) : 100;
    fprintf(stderr, "\r  %-6s [", what);
    for(int i = 0; i < W; i++) fputc(i < fill ? '#' : '-', stderr);
    fprintf(stderr, "] %3d%% (%u/%u B)", pct, done, total);
    if(done >= total) fputc('\n', stderr);
    fflush(stderr);
}

static const Part* check_sig(Programmer* pg, const Part* part, int force, int autop) {
    uint8_t sig[3];
    pg->read_sig(pg, sig);
    fprintf(stderr, "Signature: %02X %02X %02X\n", sig[0], sig[1], sig[2]);
    const Part* found = part_find_sig(sig);
    if(autop && found) {                                 /* kein -p: Teil aus Signatur waehlen */
        if(found != part) fprintf(stderr, "  -> auto-selected part: %s\n", found->name);
        return found;
    }
    if(memcmp(sig, part->sig, 3) != 0) {
        fprintf(stderr, "ftdude: signature mismatch (part %s = %02X %02X %02X)%s\n",
                part->name, part->sig[0], part->sig[1], part->sig[2], force ? " -- ignored (-F)" : "");
        if(!force) return 0;
    }
    return part;
}

int flash_write(Programmer* pg, const Part* part, const uint8_t* img, uint32_t len,
                int verify, int force, int autop, int no_erase) {
    uint32_t a; int bad = 0; double t0;
    if(pg->enter(pg) != 0) { fprintf(stderr, "ftdude: entering programming mode failed\n"); return -1; }
    { const Part* use = check_sig(pg, part, force, autop); if(!use) { pg->leave(pg); return -1; } part = use; }
    if(ftdude_dryrun) { fprintf(stderr, "[dry-run] would write %u bytes to flash (nothing erased/written/verified)\n", len); pg->leave(pg); return 0; }
    if(no_erase) fprintf(stderr, "Skipping chip erase (-D): only 1->0 bit changes take effect\n");
    else { led_ev(FLASH_PH_ERASE, 0); fprintf(stderr, "Chip erase ... (also clears EEPROM unless EESAVE fuse set)\n"); pg->chip_erase(pg); }
    led_ev(FLASH_PH_WRITE, 0);
    fprintf(stderr, "Writing %u bytes ...\n", len);
    t0 = TICK();
    for(a = 0; a < len; a += part->page) {
        int n = (len - a >= (uint32_t)part->page) ? part->page : (int)(len - a);
        if(!page_empty(&img[a], n)) pg->write_page(pg, a, &img[a], n);
        prog_bar("write", a + (uint32_t)n, len); led_ev(FLASH_PH_WRITE, 1);
    }
    fprintf(stderr, "  write:  done\n"); report("write ", len, TICK() - t0);
    if(verify) {
        uint8_t rb[256];
        led_ev(FLASH_PH_VERIFY, 0);
        fprintf(stderr, "Verify ...\n"); t0 = TICK();
        for(a = 0; a < len; a += part->page) {
            int n = (len - a >= (uint32_t)part->page) ? part->page : (int)(len - a);
            if(!page_empty(&img[a], n)) {
                pg->read_page(pg, a, rb, n);
                for(int i = 0; i < n; i++) if(rb[i] != img[a+i]) {
                    fprintf(stderr, "\nERROR: verify mismatch at 0x%04X: expected 0x%02X, read 0x%02X (stopping)\n",
                            (unsigned)(a + i), img[a+i], rb[i]);
                    report("verify", a + (uint32_t)i, TICK() - t0);
                    led_ev(FLASH_PH_ERROR, 0);
                    pg->leave(pg);
                    return 1;
                }
            }
            prog_bar("verify", a + (uint32_t)n, len); led_ev(FLASH_PH_VERIFY, 1);
        }
        report("verify", len, TICK() - t0);
        fprintf(stderr, "OK: %u bytes verified\n", len);
    }
    led_ev(FLASH_PH_DONE, 0);
    pg->leave(pg);
    return bad;
}

int flash_read(Programmer* pg, const Part* part, uint8_t* out, int autop) {
    uint32_t a; double t0;
    if(pg->enter(pg) != 0) { fprintf(stderr, "ftdude: entering programming mode failed\n"); return -1; }
    { const Part* use = check_sig(pg, part, 1, autop); if(use) part = use; }
    fprintf(stderr, "Reading %u bytes ...\n", part->flash);
    led_ev(FLASH_PH_READ, 0);
    t0 = TICK();
    for(a = 0; a < part->flash; a += part->page) {
        pg->read_page(pg, a, &out[a], part->page);
        prog_bar("read", a + (uint32_t)part->page, part->flash); led_ev(FLASH_PH_READ, 1);
    }
    report("read  ", part->flash, TICK() - t0);
    led_ev(FLASH_PH_DONE, 0);
    pg->leave(pg);
    return (int)part->flash;                              /* gelesene Bytezahl (fuer ihex_save) */
}

int flash_verify(Programmer* pg, const Part* part, const uint8_t* img, uint32_t len, int autop) {
    uint32_t a; double t0; static uint8_t rb[65536];
    if(pg->enter(pg) != 0) { fprintf(stderr, "ftdude: entering programming mode failed\n"); return -1; }
    { const Part* use = check_sig(pg, part, 1, autop); if(use) part = use; }
    fprintf(stderr, "Verify %u bytes ...\n", len);
    led_ev(FLASH_PH_VERIFY, 0);
    t0 = TICK();
    for(a = 0; a < len; a += part->page) {
        int n = (len - a >= (uint32_t)part->page) ? part->page : (int)(len - a);
        pg->read_page(pg, a, &rb[a], n);
        for(int k = 0; k < n; k++) if(rb[a+k] != img[a+k]) {
            fprintf(stderr, "\nERROR: verify mismatch at 0x%04X: expected 0x%02X, read 0x%02X (stopping)\n",
                    (unsigned)(a + k), img[a+k], rb[a+k]);
            report("verify", a + (uint32_t)k, TICK() - t0);
            led_ev(FLASH_PH_ERROR, 0);
            pg->leave(pg);
            return 1;
        }
        prog_bar("verify", a + (uint32_t)n, len); led_ev(FLASH_PH_VERIFY, 1);
    }
    report("verify", len, TICK() - t0);
    led_ev(FLASH_PH_DONE, 0);
    pg->leave(pg);
    fprintf(stderr, "OK: %u bytes verified\n", len);
    return 0;
}

/* ---- EEPROM ---------------------------------------------------------------
 * Byte-adressiert ueber pg->read_eeprom/write_eeprom. Kein Chip-Erase (der
 * loescht Flash+EEPROM); EEPROM-Bytes werden direkt geschrieben. In EE_CHUNK-
 * Haeppchen nur fuer den Fortschrittsbalken; die Prog-Schicht arbeitet byteweise. */
#define EE_CHUNK 32

int eeprom_read(Programmer* pg, const Part* part, uint8_t* out, int autop) {
    uint32_t a; double t0;
    if(!pg->read_eeprom) { fprintf(stderr, "ftdude: eeprom read not supported on this programmer\n"); return -1; }
    if(pg->enter(pg) != 0) { fprintf(stderr, "ftdude: entering programming mode failed\n"); return -1; }
    { const Part* use = check_sig(pg, part, 1, autop); if(use) part = use; }
    if(part->eeprom == 0) { fprintf(stderr, "ftdude: part %s has no EEPROM\n", part->name); pg->leave(pg); return -1; }
    fprintf(stderr, "Reading %u EEPROM bytes ...\n", part->eeprom);
    led_ev(FLASH_PH_READ, 0);
    t0 = TICK();
    for(a = 0; a < part->eeprom; a += EE_CHUNK) {
        int n = (part->eeprom - a >= (uint32_t)EE_CHUNK) ? EE_CHUNK : (int)(part->eeprom - a);
        pg->read_eeprom(pg, a, &out[a], n);
        prog_bar("read", a + (uint32_t)n, part->eeprom); led_ev(FLASH_PH_READ, 1);
    }
    report("read  ", part->eeprom, TICK() - t0);
    led_ev(FLASH_PH_DONE, 0);
    pg->leave(pg);
    return (int)part->eeprom;
}

int eeprom_write(Programmer* pg, const Part* part, const uint8_t* img, uint32_t len, int verify, int autop) {
    uint32_t a; double t0;
    if(!pg->write_eeprom) { fprintf(stderr, "ftdude: eeprom write not supported on this programmer\n"); return -1; }
    if(pg->enter(pg) != 0) { fprintf(stderr, "ftdude: entering programming mode failed\n"); return -1; }
    { const Part* use = check_sig(pg, part, 0, autop); if(!use) { pg->leave(pg); return -1; } part = use; }
    if(part->eeprom == 0) { fprintf(stderr, "ftdude: part %s has no EEPROM\n", part->name); pg->leave(pg); return -1; }
    if(len > part->eeprom) { fprintf(stderr, "  note: input %u B > EEPROM %u B, truncating\n", len, part->eeprom); len = part->eeprom; }
    if(ftdude_dryrun) { fprintf(stderr, "[dry-run] would write %u EEPROM bytes (nothing written)\n", len); pg->leave(pg); return 0; }
    uint32_t written = 0, skipped = 0;
    led_ev(FLASH_PH_WRITE, 0);
    t0 = TICK();
    if(pg->read_eeprom) {
        /* read-modify-write: aktuelle Bytes lesen, nur geaenderte schreiben
         * (schneller und schont die EEPROM-Zellen). */
        static uint8_t cur[65536];
        fprintf(stderr, "Writing %u EEPROM bytes (only changed, no chip erase) ...\n", len);
        for(a = 0; a < len; a += EE_CHUNK) {
            int n = (len - a >= (uint32_t)EE_CHUNK) ? EE_CHUNK : (int)(len - a);
            pg->read_eeprom(pg, a, &cur[a], n);
        }
        for(a = 0; a < len; a++) {
            if(img[a] != cur[a]) { pg->write_eeprom(pg, a, &img[a], 1); written++; }
            else skipped++;
            prog_bar("write", a + 1, len); led_ev(FLASH_PH_WRITE, 1);
        }
    } else {
        fprintf(stderr, "Writing %u EEPROM bytes (no chip erase) ...\n", len);
        for(a = 0; a < len; a += EE_CHUNK) {
            int n = (len - a >= (uint32_t)EE_CHUNK) ? EE_CHUNK : (int)(len - a);
            pg->write_eeprom(pg, a, &img[a], n);
            prog_bar("write", a + (uint32_t)n, len); led_ev(FLASH_PH_WRITE, 1);
        }
        written = len;
    }
    report("write ", written, TICK() - t0);
    if(pg->read_eeprom) fprintf(stderr, "  %u changed, %u unchanged (skipped)\n", written, skipped);
    if(verify && pg->read_eeprom) {
        uint8_t rb[EE_CHUNK];
        led_ev(FLASH_PH_VERIFY, 0);
        fprintf(stderr, "Verify ...\n"); t0 = TICK();
        for(a = 0; a < len; a += EE_CHUNK) {
            int n = (len - a >= (uint32_t)EE_CHUNK) ? EE_CHUNK : (int)(len - a);
            pg->read_eeprom(pg, a, rb, n);
            for(int i = 0; i < n; i++) if(rb[i] != img[a+i]) {
                fprintf(stderr, "\nERROR: EEPROM verify mismatch at 0x%04X: expected 0x%02X, read 0x%02X (stopping)\n",
                        (unsigned)(a+i), img[a+i], rb[i]);
                report("verify", a + (uint32_t)i, TICK() - t0);
                led_ev(FLASH_PH_ERROR, 0); pg->leave(pg); return 1;
            }
            prog_bar("verify", a + (uint32_t)n, len); led_ev(FLASH_PH_VERIFY, 1);
        }
        report("verify", len, TICK() - t0);
        fprintf(stderr, "OK: %u EEPROM bytes verified\n", len);
    }
    led_ev(FLASH_PH_DONE, 0);
    pg->leave(pg);
    return 0;
}

int eeprom_verify(Programmer* pg, const Part* part, const uint8_t* img, uint32_t len, int autop) {
    uint32_t a; double t0; static uint8_t rb[65536];
    if(!pg->read_eeprom) { fprintf(stderr, "ftdude: eeprom read not supported on this programmer\n"); return -1; }
    if(pg->enter(pg) != 0) { fprintf(stderr, "ftdude: entering programming mode failed\n"); return -1; }
    { const Part* use = check_sig(pg, part, 1, autop); if(use) part = use; }
    if(part->eeprom == 0) { fprintf(stderr, "ftdude: part %s has no EEPROM\n", part->name); pg->leave(pg); return -1; }
    if(len > part->eeprom) len = part->eeprom;
    fprintf(stderr, "Verify %u EEPROM bytes ...\n", len);
    led_ev(FLASH_PH_VERIFY, 0);
    t0 = TICK();
    for(a = 0; a < len; a += EE_CHUNK) {
        int n = (len - a >= (uint32_t)EE_CHUNK) ? EE_CHUNK : (int)(len - a);
        pg->read_eeprom(pg, a, &rb[a], n);
        for(int k = 0; k < n; k++) if(rb[a+k] != img[a+k]) {
            fprintf(stderr, "\nERROR: EEPROM verify mismatch at 0x%04X: expected 0x%02X, read 0x%02X (stopping)\n",
                    (unsigned)(a+k), img[a+k], rb[a+k]);
            report("verify", a + (uint32_t)k, TICK() - t0);
            led_ev(FLASH_PH_ERROR, 0); pg->leave(pg); return 1;
        }
        prog_bar("verify", a + (uint32_t)n, len); led_ev(FLASH_PH_VERIFY, 1);
    }
    report("verify", len, TICK() - t0);
    led_ev(FLASH_PH_DONE, 0);
    pg->leave(pg);
    fprintf(stderr, "OK: %u EEPROM bytes verified\n", len);
    return 0;
}
