/* MPSSE-SPI-Transport (FT2232H / C232HD / FT232H / FT4232H(A) / FT2232D /
 * HP-Serie FT2x3xHP+FT4x3xHP). Echtes 4-Draht-SPI:
 * 0x31 taktet 4 Bytes rein+raus, 0x11 nur raus (Batch fuer Page-Loads).
 * SCK muss < F_CPU/4 bleiben. Portiert aus ft2232_avrisp (hardware-bestaetigt).
 *
 * Verdrahtung (C232HD -> AVR-ICSP, 3,3 V):
 *   ADBUS0 SCK   (orange) -> ICSP 3
 *   ADBUS1 MOSI  (gelb)   -> ICSP 4
 *   ADBUS2 MISO  (gruen)  -> ICSP 1
 *   ADBUS3 RESET (braun)  -> ICSP 5 (aktiv low)
 *   3V3 (rot) -> ICSP 2 (VCC)   GND (schwarz) -> ICSP 6 */
#include "spi.h"
#include "ftd2xx.h"
#include "ftdi/ftdi_compat.h"
#include "ftdi/ftdi.h"
#include "verbose.h"
#include "common/led.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#define SCKb 0x01
#define MOSI 0x02
#define MISO 0x04
#define RESN 0x08
#define DIRM (SCKb | MOSI | RESN)   /* MISO = Eingang */

typedef struct { FT_HANDLE h; UCHAR gval, gdir; unsigned char buf[65536]; int blen; } Mp;

/* Chiptyp des Index i ermitteln (fuer die 2232D-Taktweiche). */
static DWORD mpsse_dev_type(int i) {
    DWORD fl, ty = FT_DEVICE_232H, id, lo; char ser[64], desc[128]; FT_HANDLE hh;
    if(FT_GetDeviceInfoDetail((DWORD)i, &fl, &ty, &id, &lo, ser, desc, &hh) != FT_OK)
        return FT_DEVICE_232H;   /* im Zweifel H-Verhalten */
    return ty;
}

static void put(Mp* m, unsigned char b) { if(m->blen < (int)sizeof(m->buf)) m->buf[m->blen++] = b; }
static void mp_flush(SpiXport* x) {
    Mp* m = x->ctx; DWORD wr = 0;
    if(m->blen) { ftdude_trace("mpsse", '>', m->buf, m->blen); FT_Write(m->h, m->buf, (DWORD)m->blen, &wr); m->blen = 0; }
}
static void set_pins(Mp* m) {
    led_tick();   /* Aktivitaets-Heartbeat (nur wirksam, wenn LED aktiv) */
    put(m, 0x80);
    put(m, (unsigned char)(m->gval | led_val_mask()));
    put(m, (unsigned char)(m->gdir | led_dir_mask()));
}
/* LED-Pegel aktiv nachschieben: Low-Byte als 0x80 (mit aktuellen Pin-
 * Zustaenden), High-Byte als eigenes 0x82. Landet im Kommandopuffer und
 * reitet mit dem naechsten Flush -- kein eigener USB-Transfer. Noetig,
 * weil das ISP-Paging (0x11/0x31) keine Pin-Kommandos enthaelt. */
static void mp_led_apply(void* c) {
    Mp* m = c;
    if(led_bus() == LED_BUS_HIGH) { put(m, 0x82); put(m, led_hi_val_mask()); put(m, led_hi_dir_mask()); }
    else { put(m, 0x80); put(m, (unsigned char)(m->gval | led_val_mask())); put(m, (unsigned char)(m->gdir | led_dir_mask())); }
}

static int find_mpsse(void) {
    DWORD n = 0, i, fl, ty, id, lo; char ser[64], desc[128]; FT_HANDLE hh;
    if(FT_CreateDeviceInfoList(&n) != FT_OK || n == 0) { fprintf(stderr, "ftdude: no FTDI devices\n"); return -1; }
    for(i = 0; i < n; i++) {
        if(FT_GetDeviceInfoDetail(i, &fl, &ty, &id, &lo, ser, desc, &hh) != FT_OK) continue;
        if(!FTDUDE_IS_MPSSE_TYPE(ty)) continue;
        size_t L = strlen(desc);
        if(L >= 2 && desc[L-2] == ' ' && desc[L-1] >= 'B' && desc[L-1] <= 'D') continue;  /* Kanal B..D (MPSSE-Default: A) */
        fprintf(stderr, "MPSSE FTDI: index %lu '%s' (SN '%s')\n", (unsigned long)i, desc, ser);
        return (int)i;
    }
    fprintf(stderr, "ftdude: no MPSSE-capable FTDI (FT232H/2232H/4232H/2232D/HP) found\n"); return -1;
}

static int mp_open(SpiXport* x, const char* sel, int sck_hz) {
    Mp* m = x->ctx; DWORD wr = 0, got = 0; unsigned char probe[2], sync = 0xAA;
    int idx = sel && *sel ? atoi(sel) : find_mpsse();
    if(idx < 0) return -1;
    if(ftdi_led_check_mpsse(idx)) return -1;
    /* FT2232C/D/L: MPSSE-Basistakt 12 MHz, /5-Kommando existiert nicht. */
    int is_d  = (mpsse_dev_type(idx) == FT_DEVICE_2232C);
    int base  = is_d ? 12000 : 60000;                 /* kHz */
    int khz = sck_hz > 0 ? sck_hz / 1000 : 125;
    if(khz <= 0) khz = 125;
    if(is_d && khz > 6000) khz = 6000;                /* 2232D-Maximum */
    int div = base / (2 * khz) - 1; if(div < 0) div = 0;
    if(FT_Open(idx, &m->h) != FT_OK) { fprintf(stderr, "ftdude: FT_Open(%d) failed\n", idx); return -1; }
    FT_SetBitMode(m->h, 0x00, FT_BITMODE_RESET);
    FT_SetBitMode(m->h, 0x00, FT_BITMODE_MPSSE);
    FT_SetLatencyTimer(m->h, 1);
    FT_SetUSBParameters(m->h, 65536, 65536);
    FT_SetTimeouts(m->h, 3000, 3000);
    FT_Purge(m->h, FT_PURGE_RX | FT_PURGE_TX);
    put(m, 0xAA); mp_flush(x);                       /* MPSSE-Sync */
    FT_Read(m->h, probe, 2, &got); (void)sync; (void)wr;
    if(!is_d) { put(m, 0x8A); put(m, 0x97); put(m, 0x8D); }  /* /5 aus, adaptive aus, 3-phase aus (nur H-Serie) */
    put(m, 0x86); put(m, (unsigned char)(div & 0xFF)); put(m, (unsigned char)(div >> 8));
    m->gval = RESN; m->gdir = DIRM;
    led_set_apply(mp_led_apply, m);       /* schiebt den LED-Anfangszustand in den Puffer */
    set_pins(m); mp_flush(x);
    fprintf(stderr, "Bulk-SPI: SCK ~%d kHz%s\n", base / ((div + 1) * 2), is_d ? " (FT2232D, 12 MHz base)" : "");
    return 0;
}

static int mp_xfer4(SpiXport* x, const uint8_t o[4], uint8_t i[4]) {
    Mp* m = x->ctx; unsigned char cmd[7], rx[4]; DWORD wr = 0, got = 0;
    led_tick();
    mp_flush(x);
    cmd[0] = 0x31; cmd[1] = 0x03; cmd[2] = 0x00; cmd[3] = o[0]; cmd[4] = o[1]; cmd[5] = o[2]; cmd[6] = o[3];
    ftdude_trace("mpsse", '>', cmd, 7);
    if(FT_Write(m->h, cmd, 7, &wr) != FT_OK || wr != 7) return -1;
    if(FT_Read(m->h, rx, 4, &got) != FT_OK || got != 4) return -1;
    ftdude_trace("mpsse", '<', rx, 4);
    i[0] = rx[0]; i[1] = rx[1]; i[2] = rx[2]; i[3] = rx[3];
    return 0;
}
static void mp_out4(SpiXport* x, const uint8_t o[4]) {
    Mp* m = x->ctx;
    led_tick();
    put(m, 0x11); put(m, 0x03); put(m, 0x00); put(m, o[0]); put(m, o[1]); put(m, o[2]); put(m, o[3]);
}
static int mp_read_page(SpiXport* x, const uint8_t* cmds4, int n, uint8_t* out) {
    Mp* m = x->ctx; unsigned char cmd[7*128], rx[4*128]; DWORD wr = 0, got = 0; int off = 0;
    if(n > 128) return -1;
    led_tick();
    mp_flush(x);
    for(int k = 0; k < n; k++) {
        cmd[off++] = 0x31; cmd[off++] = 0x03; cmd[off++] = 0x00;
        cmd[off++] = cmds4[k*4+0]; cmd[off++] = cmds4[k*4+1]; cmd[off++] = cmds4[k*4+2]; cmd[off++] = cmds4[k*4+3];
    }
    ftdude_trace("mpsse", '>', cmd, off);
    if(FT_Write(m->h, cmd, (DWORD)off, &wr) != FT_OK) return -1;
    if(FT_Read(m->h, rx, (DWORD)(4*n), &got) != FT_OK || (int)got != 4*n) return -1;
    ftdude_trace("mpsse", '<', rx, 4*n);
    for(int k = 0; k < n; k++) out[k] = rx[k*4+3];
    return 0;
}
static void mp_set_reset(SpiXport* x, int high) {
    Mp* m = x->ctx;
    if(high) m->gval |= RESN; else m->gval &= ~RESN;
    set_pins(m); mp_flush(x);
}
static void mp_close(SpiXport* x) { Mp* m = x->ctx; if(m->h) FT_Close(m->h); }

static Mp g_mp;
void mpsse_spi_bind(SpiXport* x);
void mpsse_spi_bind(SpiXport* x) {
    memset(&g_mp, 0, sizeof(g_mp));
    x->name = "mpsse"; x->ctx = &g_mp;
    x->open = mp_open; x->xfer4 = mp_xfer4; x->out4 = mp_out4; x->flush = mp_flush;
    x->read_page = mp_read_page; x->set_reset = mp_set_reset; x->calibrate = 0; x->close = mp_close;
}
