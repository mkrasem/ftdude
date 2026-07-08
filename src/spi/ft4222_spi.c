/* FT4222 HW-SPI-Transport. xfer4 = SingleReadWrite(4B); RESET ueber GPIO3
 * (Interface B). Portiert aus ft4222_avrisp (hardware-bestaetigt).
 * v0.5.2: --sck -> echte CLK_DIV-Stufe; Batching (ganze Page in EINEM
 * SingleReadWrite) statt ein USB-Transfer pro 4-Byte-Kommando.
 *
 * Verdrahtung (UMFT4222EV Mode 0 -> AVR-ICSP, 3,3 V; Header.Pin laut DS_UMFT4222EV):
 *   JP5.9  SCK     -> ICSP 3
 *   JP5.7  MOSI    -> ICSP 4
 *   JP5.8  MISO    -> ICSP 1
 *   JP4.7  GPIO3   -> ICSP 5 (RESET)   [GPIO3 statt GPIO2: laesst GPIO0/1/2 fuer -c lgt4222 frei]
 *   JP5.2  VOUT3V3 -> ICSP 2 (VCC)   JP4.3 GND -> ICSP 6
 *   Board in Mode 0 (A + B sichtbar); fuer 3,3 V Jumper JP8 1-2 (VCCIO = VOUT3V3) */
#include "spi.h"
#include "ftd2xx.h"
#include "libft4222.h"
#include "verbose.h"
#include "common/led.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

typedef struct { FT_HANDLE h, hg; unsigned char buf[8192]; int blen; } F;
static F f;

/* --sck (kHz) -> hoechste CLK_DIV-Stufe, deren Takt <= Wunsch (60 MHz Systemtakt). */
static FT4222_SPIClock pick_div(int want_khz, int* actual_khz) {
    static const struct { FT4222_SPIClock d; int khz; } T[] = {
        {CLK_DIV_2, 30000}, {CLK_DIV_4, 15000}, {CLK_DIV_8, 7500}, {CLK_DIV_16, 3750},
        {CLK_DIV_32, 1875}, {CLK_DIV_64, 937}, {CLK_DIV_128, 469}, {CLK_DIV_256, 234}, {CLK_DIV_512, 117},
    };
    if(want_khz > 0)
        for(unsigned i = 0; i < sizeof(T)/sizeof(T[0]); i++)
            if(T[i].khz <= want_khz) { *actual_khz = T[i].khz; return T[i].d; }
    *actual_khz = 117; return CLK_DIV_512;    /* Default / kleiner als kleinste Stufe: sicher langsam */
}

static void f_flush(SpiXport* x) {
    (void)x; static unsigned char rx[8192]; unsigned short got = 0;
    if(f.blen) {
        ftdude_trace("ft4222", '>', f.buf, f.blen);
        FT4222_SPIMaster_SingleReadWrite(f.h, rx, f.buf, (unsigned short)f.blen, &got, TRUE);
        ftdude_trace("ft4222", '<', rx, (int)got);
        f.blen = 0;
    }
}
static void f_out4(SpiXport* x, const uint8_t o[4]) {
    (void)x; led_tick(); if(f.blen + 4 <= (int)sizeof(f.buf)) { memcpy(f.buf + f.blen, o, 4); f.blen += 4; }  /* gepuffert */
}
static int f_xfer4(SpiXport* x, const uint8_t o[4], uint8_t i[4]) {
    uint16 got = 0; uint8 tx[4] = {o[0], o[1], o[2], o[3]}, rx[4] = {0, 0, 0, 0};
    led_tick();
    f_flush(x);                                 /* Ausstehendes zuerst rausschieben */
    ftdude_trace("ft4222", '>', tx, 4);
    if(FT4222_SPIMaster_SingleReadWrite(f.h, rx, tx, 4, &got, TRUE) != FT4222_OK || got != 4) return -1;
    ftdude_trace("ft4222", '<', rx, 4);
    if(i) { i[0] = rx[0]; i[1] = rx[1]; i[2] = rx[2]; i[3] = rx[3]; }
    return 0;
}
/* Ganze Seite lesen: n 4-Byte-Kommandos in EINEM SingleReadWrite; Datenbyte je 4. Byte.
 * AVR haelt RESET low (GPIO3), SS wird ignoriert -> zusammenhaengender Strom ist ok. */
static int f_read_page(SpiXport* x, const uint8_t* cmds4, int n, uint8_t* out) {
    static uint8 tx[128 * 4], rx[128 * 4]; uint16 got = 0;
    if(n > 128) return -1;
    led_tick();
    f_flush(x);
    memcpy(tx, cmds4, (size_t)n * 4);
    ftdude_trace("ft4222", '>', tx, n * 4);
    if(FT4222_SPIMaster_SingleReadWrite(f.h, rx, tx, (unsigned short)(n * 4), &got, TRUE) != FT4222_OK || (int)got != n * 4) return -1;
    ftdude_trace("ft4222", '<', rx, n * 4);
    for(int k = 0; k < n; k++) out[k] = rx[k * 4 + 3];
    return 0;
}
/* LED-Pegel nachschieben: ein FT4222_GPIO_Write auf Interface B. Eigener
 * USB-Transfer (~ms) -- deshalb dezimiert led_tick() den Heartbeat auf
 * GPIO stark (siehe led.c); Phasen-Wechsel sind selten und egal. */
static void f_led_apply(void* c) {
    (void)c;
    if(f.hg) FT4222_GPIO_Write(f.hg, (GPIO_Port)led_pin(), led_on() ? 1 : 0);
}
static void f_reset(SpiXport* x, int high) {
    (void)x;
    if(ftdude_verbose >= 2) fprintf(stderr, "[ft4222 rs] /RESET %s\n", high ? "release" : "assert");
    FT4222_GPIO_Write(f.hg, GPIO_PORT3, high ? 1 : 0);
}

/* Interface A (SPI) + B (GPIO) desselben FT4222 finden (wie im Original). */
static int find_ft4222(int* ia, int* ib) {
    DWORD n = 0, i, fl, ty, id, lo; char ser[64], desc[128]; FT_HANDLE hh; int a = -1, bb = -1;
    if(FT_CreateDeviceInfoList(&n) != FT_OK) return -1;
    for(i = 0; i < n; i++) {
        if(FT_GetDeviceInfoDetail(i, &fl, &ty, &id, &lo, ser, desc, &hh) != FT_OK) continue;
        if(!strstr(desc, "4222")) continue;
        size_t L = strlen(desc);
        if(L && desc[L-1] == 'A') a = (int)i;
        else if(L && desc[L-1] == 'B') bb = (int)i;
    }
    *ia = a; *ib = bb;
    return (a >= 0) ? 0 : -1;
}

static int f_open(SpiXport* x, const char* sel, int sck_hz) {
    (void)x; int ia = -1, ib = -1, khz = 117;
    GPIO_Dir dir[4] = { GPIO_INPUT, GPIO_INPUT, GPIO_INPUT, GPIO_OUTPUT };   /* GPIO3 = RESET (GPIO0/1/2 frei fuer lgt4222) */
    if(led_enabled() && (led_bus() != LED_BUS_GPIO || led_pin() > 2)) {
        fprintf(stderr, "ftdude: --led: on -c ft4222 use g0-g2 (GPIO3 is RESET)\n"); return -1;
    }
    if(led_enabled()) dir[led_pin()] = GPIO_OUTPUT;
    FT4222_SPIClock div = pick_div(sck_hz > 0 ? sck_hz / 1000 : 0, &khz);
    find_ft4222(&ia, &ib);                    /* IMMER A und B suchen */
    if(sel && *sel) ia = atoi(sel);           /* -P ueberschreibt nur den SPI-Index (A) */
    if(ia < 0) { fprintf(stderr, "ftdude: no FT4222 interface A (SPI) found (Mode 0? both interfaces visible?)\n"); return -1; }
    fprintf(stderr, "FT4222: SPI index %d, GPIO index %d\n", ia, ib);
    if(FT_Open(ia, &f.h) != FT_OK) { fprintf(stderr, "ftdude: FT_Open(A=%d) failed\n", ia); return -1; }
    FT4222_SetClock(f.h, SYS_CLK_60);
    if(FT4222_SPIMaster_Init(f.h, SPI_IO_SINGLE, div, CLK_IDLE_LOW, CLK_LEADING, 0x01) != FT4222_OK) {
        fprintf(stderr, "ftdude: FT4222 SPI init failed\n"); return -1;
    }
    if(ib >= 0 && FT_Open(ib, &f.hg) == FT_OK) {
        FT4222_SetSuspendOut(f.hg, 0); FT4222_SetWakeUpInterrupt(f.hg, 0);   /* GPIO2+GPIO3 als echte GPIO */
        FT4222_GPIO_Init(f.hg, dir);
        led_set_apply(f_led_apply, 0);    /* LED-Anfangszustand auf den Pin */
    } else {
        if(led_enabled()) { fprintf(stderr, "ftdude: --led: no GPIO interface (B) -- LED unavailable\n"); return -1; }
        fprintf(stderr, "ftdude: WARN no GPIO interface (RESET) -- reset unavailable\n");
    }
    fprintf(stderr, "FT4222 HW-SPI: SCK ~%d kHz\n", khz);
    return 0;
}
static void f_close(SpiXport* x) { (void)x; if(f.h) FT_Close(f.h); if(f.hg) FT_Close(f.hg); }

void ft4222_spi_bind(SpiXport* x);
void ft4222_spi_bind(SpiXport* x) {
    memset(&f, 0, sizeof(f));
    x->name = "ft4222"; x->ctx = &f;
    x->open = f_open; x->xfer4 = f_xfer4; x->out4 = f_out4; x->flush = f_flush;
    x->read_page = f_read_page; x->set_reset = f_reset; x->calibrate = 0; x->close = f_close;
}
