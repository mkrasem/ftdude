/* FT232R Sync-Bitbang-Backend fuer LGT-SWD ("poor man's LGT flasher", ohne Widerstand).
 * SWD ist bidirektional -> Richtungswechsel per FT_SetBitMode (Control-Transfer, ~1 ms).
 * Schreiben ist Bulk-Ausgang (schnell), Lesen kostet einen Wechsel pro Wort (langsam).
 *
 * UM232R-Verdrahtung -> LGT8F328P (UM232R-Pin / Signal / Bitbang-Bit):
 *   Pin 1  TXD  (D0) = SWC  -> Target SWC
 *   Pin 5  RXD  (D1) = SWD  -> Target SWD   (bidirektional)
 *   Pin 10 CTS# (D3) = RSTN -> Target RESET
 *   Pin 19 3V3 -> Target VCC (3,3V)   Pin 7/24 GND -> Target GND
 *   J1 Pins 1-2 bruecken: VIO = 3V3   (RTS#/D2 = Pin 3 unbenutzt) */
#include "prog/lgt_swd.h"
#include "ftd2xx.h"
#include "verbose.h"
#include "common/led.h"
#include "ftdi/ftdi_compat.h"   /* FT_BITMODE_CBUS_BITBANG-Fallback */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SWC  0x01   /* D0 = TXD  (UM232R Pin 1)  */
#define SWDb 0x02   /* D1 = RXD  (UM232R Pin 5), bidirektional */
#define RSTN 0x08   /* D3 = CTS# (UM232R Pin 10) */

typedef struct {
    FT_HANDLE h; int g_rd;
    unsigned char wav[16384]; int wlen;
    unsigned char rb[16384];
    int samp[1024]; int nsamp;         /* Sample-Positionen im aktuellen wav */
    uint8_t bits[1024]; int nbits;     /* akkumulierte Ergebnis-Bits fuer aktuellen exec */
    unsigned char mask; int mask_init;
} B;
static B b;

static void raw_flush(void) {
    DWORD wr = 0, got = 0;
    if(!b.wlen) return;
    FT_Purge(b.h, FT_PURGE_RX);
    ftdude_trace("swd-bitbang", '>', b.wav, b.wlen);
    if(FT_Write(b.h, b.wav, (DWORD)b.wlen, &wr) == FT_OK) {
        FT_Read(b.h, b.rb, (DWORD)b.wlen, &got);
        ftdude_trace("swd-bitbang", '<', b.rb, (int)got);
    }
    for(int s = 0; s < b.nsamp; s++) {
        int pos = b.samp[s] + b.g_rd;
        if(pos >= 0 && pos < (int)got && b.nbits < (int)sizeof(b.bits))
            b.bits[b.nbits++] = (b.rb[pos] & SWDb) ? 1 : 0;
    }
    b.nsamp = 0; b.wlen = 0;
}
static void set_mask(unsigned char mk) {
    if(b.mask_init && mk == b.mask) return;
    raw_flush();                                 /* alte Richtung fertigstellen (Samples mitnehmen) */
    FT_SetBitMode(b.h, mk, FT_BITMODE_SYNC_BITBANG);
    FT_Purge(b.h, FT_PURGE_RX | FT_PURGE_TX);
    b.mask = mk; b.mask_init = 1;
}
static void bb_emit(SwdXport* x, int swc, int swd, int swd_out, int rstn, int rstn_out) {
    (void)x;
    led_tick();   /* Aktivitaets-Heartbeat; Pegel reitet unten im Wellenform-Byte mit */
    unsigned char mk = (unsigned char)(SWC | (swd_out ? SWDb : 0) | (rstn_out ? RSTN : 0) | led_dir_mask());
    set_mask(mk);
    unsigned char v = (unsigned char)((swc ? SWC : 0) | (swd ? SWDb : 0) | (rstn ? RSTN : 0) | led_val_mask());
    if(b.wlen < (int)sizeof(b.wav)) b.wav[b.wlen++] = v;
    if(b.wlen > 15000) raw_flush();              /* Auto-Flush (Samples werden extrahiert) */
}
static void bb_sample(SwdXport* x) { (void)x; if(b.nsamp < 1024) b.samp[b.nsamp++] = b.wlen - 1; }
static int bb_exec(SwdXport* x, uint8_t* out, int maxbits) {
    (void)x; raw_flush();
    int n = b.nbits; if(n > maxbits) n = maxbits;
    for(int i = 0; i < n; i++) out[i] = b.bits[i];
    b.nbits = 0; return n;
}
static void bb_flush(SwdXport* x) { (void)x; raw_flush(); b.nbits = 0; }
static int bb_nphase(SwdXport* x) { (void)x; return 4; }
static void bb_setphase(SwdXport* x, int p) { (void)x; static const int rd[4] = {1, 0, 2, 3}; b.g_rd = rd[p & 3]; }

/* LED-Pegel nachschieben -- nur fuer den experimentellen CBUS-Weg noetig
 * (eigenes FT_SetBitMode); auf dem LOW-Bus reitet der Pegel ohnehin in
 * jedem Wellenform-Byte mit. Zur Koexistenz-Frage siehe bitbang_spi.c. */
static void bb_led_apply(void* c) {
    (void)c;
    if(led_bus() == LED_BUS_CBUS && b.h)
        FT_SetBitMode(b.h, led_cbus_mask(), FT_BITMODE_CBUS_BITBANG);
}
static int bb_open(SwdXport* x, const char* sel) {
    (void)x; int idx = sel && *sel ? atoi(sel) : 0;
    if(led_enabled() && led_bus() != LED_BUS_LOW && led_bus() != LED_BUS_CBUS) {
        fprintf(stderr, "ftdude: --led: on FT232R use d4-d7 (sync-bitbang byte) or c0-c3 (CBUS, experimental)\n"); return -1;
    }
    if(FT_Open(idx, &b.h) != FT_OK) { fprintf(stderr, "ftdude: FT_Open(%d) failed\n", idx); return -1; }
    FT_SetBitMode(b.h, (UCHAR)(SWC | SWDb | RSTN | led_dir_mask()), FT_BITMODE_SYNC_BITBANG);   /* Start: alles Ausgang */
    b.mask = (unsigned char)(SWC | SWDb | RSTN | led_dir_mask()); b.mask_init = 1;
    led_set_apply(bb_led_apply, 0);       /* CBUS-Anfangszustand (LOW: no-op) */
    FT_SetBaudRate(b.h, 62500);                  /* Pin-Rate ~1 MHz; SWD-Bit langsamer durch g_dly */
    FT_SetLatencyTimer(b.h, 2); FT_SetTimeouts(b.h, 3000, 3000);
    FT_Purge(b.h, FT_PURGE_RX | FT_PURGE_TX);
    b.g_rd = 1;
    fprintf(stderr, "FT232R sync-bitbang SWD (poor man's LGT; verify is slow)\n");
    return 0;
}
static void bb_close(SwdXport* x) { (void)x; if(b.h) FT_Close(b.h); }

void bitbang_swd_bind(SwdXport* x) {
    memset(&b, 0, sizeof(b));
    x->name = "lgt232r"; x->g_dly = 2;
    x->open = bb_open; x->emit = bb_emit; x->sample = bb_sample; x->exec = bb_exec; x->flush = bb_flush;
    x->nphase = bb_nphase; x->setphase = bb_setphase; x->close = bb_close; x->ctx = &b;
}
