/* FT4222 GPIO-Backend fuer LGT-SWD ("poor man's LGT" #3). SWC/SWD/RSTN als reine GPIOs
 * bit-gebangt. KEIN Wellenform-Batching wie beim FT232R -- jeder Pin-Toggle und jeder
 * SWD-Read ist ein eigener USB-Transfer (~sub-ms..ms). Folge: --id in ~1 s brauchbar,
 * --flash --no-verify zaeh, Verify/Dump praktisch unbenutzbar langsam. Fuer die Ehre. :)
 * v0.8.6: Wegwerf-Read nach SWD->Eingang (Settling-Versuch, brachte nichts).
 * v0.8.7: alle GPIO-Write/Read pruefen Status + Retry (gpio_w/gpio_r) -- fasst verschluckte
 *         USB-Transaktionen als Ursache der wandernden Bit-Fehler ins Auge; Zaehler g_txerr.
 *
 * Verdrahtung (UMFT4222EV Mode 0, Interface B -> LGT8F328P, 3,3 V; Header.Pin laut DS):
 *   JP4.4  GPIO0 SWC  -> Target SWC
 *   JP4.5  GPIO1 SWD  -> Target SWD   (bidirektional)
 *   JP4.6  GPIO2 RSTN -> Target RESET (SetSuspendOut(0) gibt GPIO2 frei)
 *   JP5.2  VOUT3V3 -> Target VCC   JP4.3 GND -> Target GND
 *   fuer 3,3 V Jumper JP8 1-2 (VCCIO = VOUT3V3) */
#include "prog/lgt_swd.h"
#include "ftd2xx.h"
#include "libft4222.h"
#include "common/led.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define P_SWC  GPIO_PORT0
#define P_SWD  GPIO_PORT1
#define P_RSTN GPIO_PORT2

typedef struct {
    FT_HANDLE h;
    int lswc, lswd, lout, lrstn, lrout;   /* letzter Zustand; -1 = unbekannt */
    uint8_t bits[1024]; int nbits;
} G;
static G g;

/* GPIO-Write/Read mit Retry: FT4222_GPIO_* kann ueber die vielen USB-Transaktionen
 * gelegentlich einen Fehler zurueckgeben -- ohne Pruefung wuerde der Pegelwechsel
 * still verschluckt (sporadischer, wandernder Bit-Fehler). Wir pruefen den Status
 * und wiederholen bis zu 4x. g_txerr zaehlt die (nach Retry verbliebenen) Fehler. */
static unsigned long g_txerr = 0;
static void gpio_w(GPIO_Port p, int v) {
    for(int t = 0; t < 4; t++) { if(FT4222_GPIO_Write(g.h, p, v) == FT4222_OK) return; }
    g_txerr++;
}
static int gpio_r(GPIO_Port p) {
    int v = 0;
    for(int t = 0; t < 4; t++) { if(FT4222_GPIO_Read(g.h, p, &v) == FT4222_OK) return v ? 1 : 0; }
    g_txerr++; return v ? 1 : 0;
}

static void set_dir(int swd_out, int rstn_out) {
    GPIO_Dir d[4];
    d[0] = GPIO_OUTPUT;                          /* SWC immer Ausgang */
    d[1] = swd_out  ? GPIO_OUTPUT : GPIO_INPUT;  /* SWD bidirektional */
    d[2] = rstn_out ? GPIO_OUTPUT : GPIO_INPUT;
    d[3] = led_enabled() ? GPIO_OUTPUT : GPIO_INPUT;   /* GPIO3 = Status-LED (--led g3) */
    FT4222_GPIO_Init(g.h, d);
    if(led_enabled()) gpio_w(GPIO_PORT3, led_on());    /* Pegel nach Re-Init nachziehen */
    if(!swd_out) { (void)gpio_r(P_SWD); }        /* Eingang settlen (Wegwerf-Read) */
}
/* LED-Pegel nachschieben: ein GPIO-Write auf GPIO3. Eigener USB-Transfer
 * (~ms) -- led_tick() dezimiert den Heartbeat auf GPIO deshalb stark. */
static void g_led_apply(void* c) { (void)c; gpio_w(GPIO_PORT3, led_on()); }
static void g_emit(SwdXport* x, int swc, int swd, int swd_out, int rstn, int rstn_out) {
    (void)x;
    led_tick();
    if(swd_out != g.lout || rstn_out != g.lrout) {          /* Richtungswechsel */
        set_dir(swd_out, rstn_out);
        g.lout = swd_out; g.lrout = rstn_out;
        g.lswc = g.lswd = g.lrstn = -1;                     /* nach Init neu schreiben */
    }
    if(swc != g.lswc) { gpio_w(P_SWC, swc); g.lswc = swc; }
    if(swd_out && swd != g.lswd) { gpio_w(P_SWD, swd); g.lswd = swd; }
    if(rstn_out && rstn != g.lrstn) { gpio_w(P_RSTN, rstn); g.lrstn = rstn; }
}
static void g_sample(SwdXport* x) {
    (void)x;
    int v = gpio_r(P_SWD);
    if(g.nbits < (int)sizeof(g.bits)) g.bits[g.nbits++] = (uint8_t)v;
}
static int g_exec(SwdXport* x, uint8_t* out, int maxbits) {
    (void)x; int n = g.nbits; if(n > maxbits) n = maxbits;
    for(int i = 0; i < n; i++) out[i] = g.bits[i];
    g.nbits = 0; return n;
}
static void g_flush(SwdXport* x) { (void)x; }   /* alles sofort, kein Puffer */

static int find_ft4222_b(void) {                /* Interface B (GPIO) */
    DWORD n = 0, i, fl, ty, id, lo; char ser[64], desc[128]; FT_HANDLE hh; int b = -1;
    if(FT_CreateDeviceInfoList(&n) != FT_OK) return -1;
    for(i = 0; i < n; i++) {
        if(FT_GetDeviceInfoDetail(i, &fl, &ty, &id, &lo, ser, desc, &hh) != FT_OK) continue;
        if(!strstr(desc, "4222")) continue;
        size_t L = strlen(desc);
        if(L && desc[L-1] == 'B') b = (int)i;
    }
    return b;
}
static int g_open(SwdXport* x, const char* sel) {
    (void)x; int idx = sel && *sel ? atoi(sel) : find_ft4222_b();
    if(idx < 0) { fprintf(stderr, "ftdude: no FT4222 GPIO interface (B) found (Mode 0? both interfaces visible?)\n"); return -1; }
    if(led_enabled() && (led_bus() != LED_BUS_GPIO || led_pin() != 3)) {
        fprintf(stderr, "ftdude: --led: on -c lgt4222 use g3 (GPIO0-2 are SWC/SWD/RESET)\n"); return -1;
    }
    if(FT_Open(idx, &g.h) != FT_OK) { fprintf(stderr, "ftdude: FT_Open(B=%d) failed\n", idx); return -1; }
    FT4222_SetSuspendOut(g.h, 0);               /* GPIO2 (RSTN) freigeben (Default = Suspend-Out) */
    if(led_enabled()) FT4222_SetWakeUpInterrupt(g.h, 0);   /* GPIO3 (LED) freigeben (Default = Wakeup) */
    { GPIO_Dir d[4] = { GPIO_OUTPUT, GPIO_OUTPUT, GPIO_OUTPUT, led_enabled() ? GPIO_OUTPUT : GPIO_INPUT };
      FT4222_GPIO_Init(g.h, d); }
    led_set_apply(g_led_apply, 0);              /* LED-Anfangszustand auf den Pin */
    g.lswc = g.lswd = g.lrstn = g.lout = g.lrout = -1;
    fprintf(stderr, "FT4222 GPIO-SWD (poor man's LGT #3; VERY slow -- use --id / --flash --no-verify)\n");
    return 0;
}
static void g_close(SwdXport* x) {
    (void)x;
    if(g_txerr) fprintf(stderr, "ftdude: WARNING %lu GPIO transactions failed even after retry\n", g_txerr);
    if(g.h) { FT4222_UnInitialize(g.h); FT_Close(g.h); }
}

void ft4222_swd_bind(SwdXport* x) {
    memset(&g, 0, sizeof(g));
    x->name = "lgt4222"; x->g_dly = 0;          /* jede GPIO-Transaktion ist schon ~ms -> kein Extra-Delay */
    x->open = g_open; x->emit = g_emit; x->sample = g_sample; x->exec = g_exec; x->flush = g_flush;
    x->nphase = 0; x->setphase = 0;             /* GPIO-Read ist sofort (nicht gepipelined) -> keine Phase */
    x->close = g_close; x->ctx = &g;
}
