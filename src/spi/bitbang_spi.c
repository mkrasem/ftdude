/* Sync-Bitbang-Transport (FT232R/UM232R). Wellenform pro SPI-Bit = 2 Pin-Updates.
 * Kernfixe aus ft232r_avrisp (hardware-bestaetigt): RX-Purge + Pipeline-Pad vor
 * jedem Transfer; RD_DELAY-Lesephase wird in calibrate() automatisch gesucht.
 *
 * UM232R-Verdrahtung -> AVR-ICSP (UM232R-Pin / Signal / Bitbang-Bit):
 *   Pin 1  TXD  (D0) = SCK   -> ICSP 3
 *   Pin 5  RXD  (D1) = MOSI  -> ICSP 4
 *   Pin 3  RTS# (D2) = MISO  -> ICSP 1
 *   Pin 10 CTS# (D3) = RESET -> ICSP 5
 *   Pin 19 3V3 -> ICSP 2 (VCC 3,3V)   Pin 7/24 GND -> ICSP 6
 *   J1 Pins 1-2 bruecken: VIO = 3V3 -> 3,3-V-Pegel auf den Bitbang-Pins */
#include "spi.h"
#include "verbose.h"
#include "ftd2xx.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include "common/util.h"
#include "common/led.h"
#include "ftdi/ftdi_compat.h"   /* FT_BITMODE_CBUS_BITBANG-Fallback */

#define SCKb 0x01   /* D0 = TXD  (UM232R Pin 1)  */
#define MOSI 0x02   /* D1 = RXD  (UM232R Pin 5)  */
#define MISO 0x04   /* D2 = RTS# (UM232R Pin 3)  */
#define RESN 0x08   /* D3 = CTS# (UM232R Pin 10) */
#define DIRM (SCKb | MOSI | RESN)

typedef struct { FT_HANDLE h; unsigned char base; int g_rd;
                 unsigned char sb[16384], rb[16384]; int slen; } B;
static B b;

static void sb_byte(uint8_t data) {
    if(b.slen + 20 > (int)sizeof(b.sb)) return;                           /* Ueberlauf-Schutz */
    for(int bit = 0; bit < 8; bit++) {
        unsigned char st = (unsigned char)(b.base | ((data & 0x80) ? MOSI : 0)); data <<= 1;
        b.sb[b.slen++] = st; b.sb[b.slen++] = (unsigned char)(st | SCKb);
    }
}
static int sb_go(void) {
    DWORD wr = 0, got = 0;
    if(!b.slen) return 0;
    b.sb[b.slen++] = b.base; b.sb[b.slen++] = b.base; b.sb[b.slen++] = b.base; b.sb[b.slen++] = b.base;  /* Pad */
    FT_Purge(b.h, FT_PURGE_RX);
    ftdude_trace("bitbang", '>', b.sb, b.slen);
    if(FT_Write(b.h, b.sb, (DWORD)b.slen, &wr) != FT_OK || (int)wr != b.slen) { b.slen = 0; return -1; }
    FT_Read(b.h, b.rb, (DWORD)b.slen, &got);
    ftdude_trace("bitbang", '<', b.rb, (int)got);
    b.slen = 0; return 0;
}
static uint8_t sb_miso(int k) {
    int base = k * 16; uint8_t v = 0;
    for(int bit = 0; bit < 8; bit++) if(b.rb[base + bit*2 + 1 + b.g_rd] & MISO) v |= (uint8_t)(0x80 >> bit);
    return v;
}
/* LED-Pegel ins Ruhe-/Basisbyte uebernehmen: sb_byte() und bb_reset()
 * senden b.base ohnehin -- das LED-Bit reitet ab dem naechsten Wellenform-
 * Byte mit, ohne eigenen USB-Transfer. */
static void bb_led_apply(void* c) {
    B* p = c;
    if(led_bus() == LED_BUS_CBUS) {
        /* EXPERIMENTELL: CBUS-Bitbang (0x20) neben dem laufenden Sync-
         * Bitbang. FTDI sagt die Koexistenz nur fuer den UART zu; faellt
         * der Hauptmodus, schlaegt der naechste Batch-Read sofort fehl
         * (lauter Fehler, kein stilles Weiterlaufen). Plan B, falls die
         * Bank Nein sagt: nach jedem CBUS-Write den Sync-Bitbang-Modus
         * neu setzen. Pin vorher in FT_Prog auf I/O MODE stellen. */
        if(p->h) FT_SetBitMode(p->h, led_cbus_mask(), FT_BITMODE_CBUS_BITBANG);
        return;
    }
    p->base = (unsigned char)((p->base & (unsigned char)~led_dir_mask()) | led_val_mask());
}
static void bb_reset(SpiXport* x, int high) {
    DWORD wr = 0; (void)x;
    if(high) b.base |= RESN; else b.base &= ~RESN;
    ftdude_trace("bitbang", '>', &b.base, 1);
    FT_Write(b.h, &b.base, 1, &wr);
}
static void bb_flush(SpiXport* x);   /* fwd */
static int bb_xfer4(SpiXport* x, const uint8_t o[4], uint8_t i[4]) {
    led_tick();
    bb_flush(x);                                     /* Ausstehendes zuerst rausschieben */
    b.slen = 0; sb_byte(o[0]); sb_byte(o[1]); sb_byte(o[2]); sb_byte(o[3]);
    if(sb_go() != 0) return -1;
    if(i) { i[0]=sb_miso(0); i[1]=sb_miso(1); i[2]=sb_miso(2); i[3]=sb_miso(3); }
    return 0;
}
static void bb_out4(SpiXport* x, const uint8_t o[4]) {   /* nur puffern (Batch) */
    (void)x; led_tick(); sb_byte(o[0]); sb_byte(o[1]); sb_byte(o[2]); sb_byte(o[3]);
}
/* Ganze Page lesen: n 4-Byte-Kommandos in EINE Bitbang-Wellenform; Datenbyte = 4. Byte je Kommando.
 * Die RD_DELAY-Lesephase gilt gleichfoermig ueber den ganzen Strom -> sb_miso(4k+3). */
static int bb_read_page(SpiXport* x, const uint8_t* cmds4, int n, uint8_t* out) {
    (void)x;
    if(n > 128) return -1;
    led_tick();
    b.slen = 0;
    for(int k = 0; k < n; k++) { sb_byte(cmds4[k*4]); sb_byte(cmds4[k*4+1]); sb_byte(cmds4[k*4+2]); sb_byte(cmds4[k*4+3]); }
    if(sb_go() != 0) return -1;
    for(int k = 0; k < n; k++) out[k] = sb_miso(4*k + 3);
    return 0;
}
static void bb_flush(SpiXport* x) { (void)x; if(b.slen) sb_go(); }   /* gepufferte out4 in EINEM Transfer */

static int bb_calibrate(SpiXport* x) {
    static const int rds[4] = {1, 0, 2, 3};
    uint8_t o[4] = {0xAC, 0x53, 0, 0}, r[4];
    for(int ri = 0; ri < 4; ri++) {
        b.g_rd = rds[ri];
        for(int t = 0; t < 3; t++) {
            bb_reset(x, 1); msleep(2);
            bb_reset(x, 0); msleep(30);
            if(bb_xfer4(x, o, r) != 0) continue;
            if(ftdude_verbose) fprintf(stderr, "  RD_DELAY=%d try %d: %02X %02X %02X %02X (want xx xx 53 xx)\n", b.g_rd, t, r[0], r[1], r[2], r[3]);
            if(r[2] == 0x53) { if(ftdude_verbose) fprintf(stderr, "read phase found: RD_DELAY=%d\n", b.g_rd); return 0; }
        }
    }
    fprintf(stderr, "ftdude: no 0x53 echo (RD_DELAY 0..3) -- check MISO/D2 wiring\n");
    return -1;
}

static int bb_open(SpiXport* x, const char* sel, int sck_hz) {
    (void)x; int idx = sel && *sel ? atoi(sel) : 0;
    int khz = sck_hz > 0 ? sck_hz / 1000 : 125;
    if(led_enabled() && led_bus() != LED_BUS_LOW && led_bus() != LED_BUS_CBUS) {
        fprintf(stderr, "ftdude: --led: on FT232R use d4-d7 (sync-bitbang byte) or c0-c3 (CBUS, experimental)\n"); return -1;
    }
    ULONG baud = (ULONG)(khz * 1000);               /* Pin-Rate = 16*baud, SCK = pinrate/2 = 8*baud... */
    if(FT_Open(idx, &b.h) != FT_OK) { fprintf(stderr, "ftdude: FT_Open(%d) failed\n", idx); return -1; }
    FT_SetBitMode(b.h, (UCHAR)(DIRM | led_dir_mask()), FT_BITMODE_SYNC_BITBANG);
    FT_SetBaudRate(b.h, baud);                       /* effektiv ~SCK khz */
    FT_SetLatencyTimer(b.h, 2);
    FT_SetTimeouts(b.h, 3000, 3000);
    FT_Purge(b.h, FT_PURGE_RX | FT_PURGE_TX);
    b.base = RESN; b.g_rd = 1;
    led_set_apply(bb_led_apply, &b);      /* LED-Anfangszustand ins Basisbyte */
    { DWORD wr = 0; FT_Write(b.h, &b.base, 1, &wr); }
    fprintf(stderr, "Sync-bitbang: SCK ~%d kHz\n", khz);
    return 0;
}
static void bb_close(SpiXport* x) { (void)x; if(b.h) FT_Close(b.h); }

void bitbang_spi_bind(SpiXport* x);
void bitbang_spi_bind(SpiXport* x) {
    memset(&b, 0, sizeof(b));
    x->name = "bitbang"; x->ctx = &b;
    x->open = bb_open; x->xfer4 = bb_xfer4; x->out4 = bb_out4; x->flush = bb_flush;
    x->read_page = bb_read_page; x->set_reset = bb_reset; x->calibrate = bb_calibrate; x->close = bb_close;
}
