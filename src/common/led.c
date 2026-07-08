/* led.c  -  Zustand, Muster und Hardware-Anbindung der Status-LED.
 *
 * Muster (Phase -> Verhalten):
 *   IDLE    Heartbeat: Toggle je led_tick(), je Bus dezimiert (s.u.)
 *   ERASE   Dauer-AN
 *   WRITE   Toggle je Fortschritts-Puls (eine Page / ein Chunk)
 *   VERIFY  Toggle je 2. Puls (halbe Blinkrate)
 *   READ    Toggle je 4. Puls (viertel Blinkrate)
 *   DONE    AUS und bleibt aus  (Erfolg: LED endet dunkel)
 *   ERROR   AN und rastet ein   (Fehler bleibt bis zum Ende sichtbar;
 *                                nur LED_PH_IDLE loest wieder)
 *
 * Heartbeat-Teiler je Bus: LOW reitet gratis in ohnehin gesendeten
 * Kommandos mit -> Teiler 1. Ein HIGH-Wechsel kostet ein eigenes
 * 0x82-Kommando (3 B im Strom) -> Teiler 8. Ein GPIO-Wechsel kostet
 * einen eigenen USB-Transfer (~ms) -> Teiler 32. Ein CBUS-Wechsel kostet
 * ein eigenes FT_SetBitMode und faellt mitten in stark gepufferte
 * Wellenformen (bitbang_swd emittiert je Halbbit) -> Teiler 1024; die
 * Anzeige tragen dort die Phasen-Muster (ein Ereignis je Page). */
#include "common/led.h"
#include <stdio.h>
#include <ctype.h>

static LedBus        g_bus  = LED_BUS_NONE;
static int           g_pin  = -1;
static unsigned char g_mask = 0;     /* Pin-Maske im jeweiligen Bus-Byte */
static int           g_on   = 0;     /* aktueller Soll-Pegel             */
static int           g_ph   = LED_PH_IDLE;
static unsigned      g_ticks = 0, g_pulses = 0, g_div = 1;
static void (*g_apply)(void*) = 0;
static void* g_actx = 0;

static void apply(void) { if(g_bus != LED_BUS_NONE && g_apply) g_apply(g_actx); }

int led_parse(const char* spec) {
    const char* s = spec; LedBus bus; int lo, hi; char b0, b1;
    if(!s || !*s) goto bad;
    b0 = (char)tolower((unsigned char)s[0]);
    b1 = s[1] ? (char)tolower((unsigned char)s[1]) : 0;
    if(b0 == 'a' && b1 == 'd')      { bus = LED_BUS_LOW;  lo = 4; hi = 7; s += 2; }
    else if(b0 == 'a' && b1 == 'c') { bus = LED_BUS_HIGH; lo = 0; hi = 7; s += 2; }
    else if(b0 == 'd')              { bus = LED_BUS_LOW;  lo = 4; hi = 7; s += 1; }
    else if(b0 == 'g')              { bus = LED_BUS_GPIO; lo = 0; hi = 3; s += 1; }
    else if(b0 == 'c')              { bus = LED_BUS_CBUS; lo = 0; hi = 3; s += 1; }   /* FT232R, experimentell */
    else if(b0 >= '0' && b0 <= '9') { bus = LED_BUS_LOW;  lo = 4; hi = 7; }   /* nackte Zahl = ADBUS (kompatibel zu alpha.1) */
    else goto bad;
    if(s[0] < '0' || s[0] > '9' || s[1]) goto bad;        /* genau eine Ziffer */
    if(s[0] - '0' < lo || s[0] - '0' > hi) goto bad;
    g_bus = bus; g_pin = s[0] - '0'; g_mask = (unsigned char)(1u << g_pin);
    g_on = 0; g_ph = LED_PH_IDLE; g_ticks = g_pulses = 0;
    g_div = (bus == LED_BUS_HIGH) ? 8u : (bus == LED_BUS_GPIO) ? 32u
          : (bus == LED_BUS_CBUS) ? 1024u : 1u;
    return 0;
bad:
    fprintf(stderr, "ftdude: --led: invalid pin '%s' (use 4-7 / ad4-ad7 / d4-d7, ac0-ac7, g0-g3, c0-c3)\n",
            spec ? spec : "");
    return -1;
}

LedBus led_bus(void)  { return g_bus; }
int led_pin(void)     { return g_bus == LED_BUS_NONE ? -1 : g_pin; }
int led_enabled(void) { return g_bus != LED_BUS_NONE; }
int led_on(void)      { return g_bus != LED_BUS_NONE && g_on; }

static unsigned char dmsk(LedBus b) { return g_bus == b ? g_mask : 0; }
static unsigned char vmsk(LedBus b) { return (g_bus == b && g_on) ? g_mask : 0; }
unsigned char led_dir_mask(void)    { return dmsk(LED_BUS_LOW); }
unsigned char led_val_mask(void)    { return vmsk(LED_BUS_LOW); }
unsigned char led_hi_dir_mask(void) { return dmsk(LED_BUS_HIGH); }
unsigned char led_hi_val_mask(void) { return vmsk(LED_BUS_HIGH); }
unsigned char led_cbus_mask(void) {
    if(g_bus != LED_BUS_CBUS) return 0;
    return (unsigned char)((unsigned)(g_mask << 4) | (g_on ? g_mask : 0u));
}

void led_set_apply(void (*fn)(void*), void* ctx) {
    g_apply = fn; g_actx = ctx;
    apply();                            /* Anfangszustand auf die Hardware */
}

void led_set(int on)  { g_on = on ? 1 : 0; }
void led_toggle(void) { g_on = !g_on; }

void led_tick(void) {
    if(g_bus == LED_BUS_NONE || g_ph != LED_PH_IDLE) return;
    if(++g_ticks % g_div) return;
    g_on = !g_on; apply();
}

void led_phase(int ph) {
    if(g_bus == LED_BUS_NONE) return;
    if(g_ph == LED_PH_ERROR && ph != LED_PH_IDLE) return;   /* ERROR rastet ein */
    g_ph = ph; g_pulses = 0;
    switch(ph) {
        case LED_PH_ERASE: case LED_PH_WRITE: case LED_PH_VERIFY:
        case LED_PH_READ:  case LED_PH_ERROR: g_on = 1; break;
        default:                              g_on = 0; break;   /* IDLE, DONE */
    }
    apply();
}

void led_pulse(void) {
    if(g_bus == LED_BUS_NONE) return;
    unsigned n = ++g_pulses;
    switch(g_ph) {
        case LED_PH_WRITE:                       g_on = !g_on; apply();   break;
        case LED_PH_VERIFY: if((n & 1u) == 0)  { g_on = !g_on; apply(); } break;
        case LED_PH_READ:   if((n & 3u) == 0)  { g_on = !g_on; apply(); } break;
        default: break;   /* IDLE/ERASE/DONE/ERROR: Puls ohne Wirkung */
    }
}
