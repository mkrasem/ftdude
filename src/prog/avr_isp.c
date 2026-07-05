/* Generischer AVR-ISP-Programmer: eine Implementierung, drei Transporte.
 * Portiert aus ft2232_avrisp (hardware-bestaetigt); der Transport liefert nur
 * "4-Byte-SPI rein/raus". */
#define _POSIX_C_SOURCE 199309L
#include "avr_isp.h"
#include "common/util.h"
#include "verbose.h"
#include <stdio.h>

#define X(pg) ((SpiXport*)(pg)->ctx)

static int avr_open(Programmer* pg, const char* port, int sck_hz) { return X(pg)->open(X(pg), port, sck_hz); }
static void avr_close(Programmer* pg) { if(X(pg)->close) X(pg)->close(X(pg)); }

static void wait_ready(SpiXport* x) {
    uint8_t o[4] = {0xF0, 0, 0, 0}, i[4];
    for(int k = 0; k < 500; k++) { if(x->xfer4(x, o, i) == 0 && !(i[3] & 1)) return; msleep(1); }
}

/* Prog-Mode betreten. Bitbang bringt seine RD_DELAY-Kalibrierung selbst mit. */
static int avr_enter(Programmer* pg) {
    SpiXport* x = X(pg);
    if(x->calibrate) return x->calibrate(x);
    for(int t = 0; t < 12; t++) {
        uint8_t o[4] = {0xAC, 0x53, 0, 0}, i[4];
        x->set_reset(x, 1); msleep(2);
        x->set_reset(x, 0); msleep(30);
        if(x->xfer4(x, o, i) != 0) continue;
        if(ftdude_verbose && t < 4) fprintf(stderr, "  try %d: %02X %02X %02X %02X (want xx xx 53 xx)\n", t, i[0], i[1], i[2], i[3]);
        if(i[2] == 0x53) return 0;
    }
    return -1;
}

static void avr_read_sig(Programmer* pg, uint8_t sig[3]) {
    SpiXport* x = X(pg);
    for(int i = 0; i < 3; i++) { uint8_t o[4] = {0x30, 0, (uint8_t)i, 0}, r[4]; x->xfer4(x, o, r); sig[i] = r[3]; }
}

static void avr_chip_erase(Programmer* pg) {
    SpiXport* x = X(pg);
    uint8_t o[4] = {0xAC, 0x80, 0, 0}, i[4];
    x->xfer4(x, o, i); msleep(20); wait_ready(x);
}

static void avr_write_page(Programmer* pg, uint32_t base, const uint8_t* buf, int n) {
    SpiXport* x = X(pg);
    uint16_t wbase = (uint16_t)(base / 2u);
    for(int b = 0; b < n; b += 2) {
        uint8_t w = (uint8_t)(b / 2);
        uint8_t lo[4] = {0x40, 0, w, buf[b]};
        uint8_t hi[4] = {0x48, 0, w, (b + 1 < n) ? buf[b + 1] : 0xFF};
        x->out4(x, lo); x->out4(x, hi);            /* Loads (gepuffert bei MPSSE) */
    }
    { uint8_t wp[4] = {0x4C, (uint8_t)(wbase >> 8), (uint8_t)(wbase & 0xFF), 0}; x->out4(x, wp); }
    x->flush(x);                                    /* alles in EINEM Transfer (MPSSE) */
    msleep(4); wait_ready(x);
}

static void avr_read_page(Programmer* pg, uint32_t base, uint8_t* buf, int n) {
    SpiXport* x = X(pg);
    if(x->read_page) {                              /* Batch-Read (MPSSE), 1 Round-Trip */
        uint8_t cmds[128 * 4];                      /* n volle 4-Byte-Lesekommandos */
        for(int k = 0; k < n && k < 128; k++) {
            uint32_t ba = base + k; uint16_t wa = (uint16_t)(ba >> 1);
            cmds[k*4+0] = (uint8_t)((ba & 1u) ? 0x28 : 0x20);
            cmds[k*4+1] = (uint8_t)(wa >> 8); cmds[k*4+2] = (uint8_t)(wa & 0xFF); cmds[k*4+3] = 0;
        }
        if(x->read_page(x, cmds, n, buf) == 0) return;
    }
    for(int k = 0; k < n; k++) {                    /* generisch: pro Byte ein xfer4 */
        uint32_t ba = base + k; uint16_t wa = (uint16_t)(ba >> 1);
        uint8_t o[4] = {(uint8_t)((ba & 1u) ? 0x28 : 0x20), (uint8_t)(wa >> 8), (uint8_t)(wa & 0xFF), 0}, r[4];
        x->xfer4(x, o, r); buf[k] = r[3];
    }
}

static void avr_leave(Programmer* pg) { X(pg)->set_reset(X(pg), 1); }   /* RESET frei -> Target laeuft */

/* Fuses/Lock (Standard-AVR-ISP-Kommandos). */
static void avr_read_fuses(Programmer* pg, uint8_t out[4]) {
    SpiXport* x = X(pg); uint8_t r[4];
    uint8_t lf[4] = {0x50, 0x00, 0, 0};   x->xfer4(x, lf, r); out[0] = r[3];   /* lfuse */
    uint8_t hf[4] = {0x58, 0x08, 0, 0};   x->xfer4(x, hf, r); out[1] = r[3];   /* hfuse */
    uint8_t ef[4] = {0x50, 0x08, 0, 0};   x->xfer4(x, ef, r); out[2] = r[3];   /* efuse */
    uint8_t lk[4] = {0x58, 0x00, 0, 0};   x->xfer4(x, lk, r); out[3] = r[3];   /* lock  */
}
static void avr_write_fuse(Programmer* pg, char which, uint8_t v) {
    SpiXport* x = X(pg); uint8_t r[4]; uint8_t cmd2;
    switch(which) {
        case 'l': cmd2 = 0xA0; break;
        case 'h': cmd2 = 0xA8; break;
        case 'e': cmd2 = 0xA4; break;
        case 'k': cmd2 = 0xE0; break;    /* lock */
        default: return;
    }
    uint8_t o[4] = {0xAC, cmd2, 0x00, v}; x->xfer4(x, o, r); wait_ready(x);
}

/* EEPROM byte-weise (Standard-AVR-ISP-Kommandos):
 *   Read  EEPROM: 0xA0, addr_hi, addr_lo, 0   -> 4. Byte = Daten
 *   Write EEPROM: 0xC0, addr_hi, addr_lo, data -> danach Schreibzyklus abwarten. */
static void avr_read_eeprom(Programmer* pg, uint32_t addr, uint8_t* buf, int n) {
    SpiXport* x = X(pg);
    for(int k = 0; k < n; k++) {
        uint16_t a = (uint16_t)(addr + k);
        uint8_t o[4] = {0xA0, (uint8_t)(a >> 8), (uint8_t)(a & 0xFF), 0}, r[4];
        x->xfer4(x, o, r); buf[k] = r[3];
    }
}
static void avr_write_eeprom(Programmer* pg, uint32_t addr, const uint8_t* buf, int n) {
    SpiXport* x = X(pg);
    for(int k = 0; k < n; k++) {
        uint16_t a = (uint16_t)(addr + k);
        uint8_t o[4] = {0xC0, (uint8_t)(a >> 8), (uint8_t)(a & 0xFF), buf[k]}, r[4];
        x->xfer4(x, o, r); wait_ready(x);                 /* RDY/BSY: EEPROM-Schreibzyklus abwarten */
    }
}

void avr_isp_bind(Programmer* pg, SpiXport* xport) {
    pg->name = "avr_isp";
    pg->ctx = xport;
    pg->open = avr_open;
    pg->enter = avr_enter;
    pg->read_sig = avr_read_sig;
    pg->chip_erase = avr_chip_erase;
    pg->write_page = avr_write_page;
    pg->read_page = avr_read_page;
    pg->read_fuses = avr_read_fuses;
    pg->write_fuse = avr_write_fuse;
    pg->read_eeprom = avr_read_eeprom;
    pg->write_eeprom = avr_write_eeprom;
    pg->leave = avr_leave;
    pg->close = avr_close;
}
