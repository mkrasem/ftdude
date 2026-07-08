/* led_test.c  -  Standalone-Unit-Test fuer src/common/led.c (kein SDK noetig).
 *
 * Bauen und ausfuehren:
 *   gcc -std=c11 -Isrc test/led_test.c src/common/led.c -o led_test && ./led_test
 *
 * Prueft: Parser (gueltig/ungueltig, Konfig bleibt bei Fehler erhalten),
 * Bus-gefilterte Masken, Heartbeat-Teiler je Bus (LOW 1 / HIGH 8 / GPIO 32),
 * Apply-Aufruf bei Registrierung und Zustandswechsel, Phasen-Muster
 * (ERASE/WRITE/VERIFY/READ/DONE) und die ERROR-Rastung. Deckt auch den
 * Aus-Zustand ab (keine Apply-Aufrufe, Masken 0 -> byteidentischer Strom).
 */
#include "common/led.h"
#include <stdio.h>

static int fails = 0;
#define CHECK(cond, msg) do { if(!(cond)) { printf("FAIL: %s\n", msg); fails++; } } while(0)

static int napply = 0;
static void count_apply(void* ctx) { (void)ctx; napply++; }

int main(void) {
    /* --- Aus-Zustand: alles wirkungslos ------------------------------- */
    led_set_apply(count_apply, 0);
    CHECK(napply == 0, "aus: Registrierung darf Apply nicht rufen");
    for(int i = 0; i < 100; i++) led_tick();
    led_phase(LED_PH_WRITE); led_pulse();
    CHECK(napply == 0, "aus: Tick/Phase/Puls duerfen Apply nicht rufen");
    CHECK(!led_enabled() && led_pin() == -1, "aus: enabled/pin");
    CHECK(led_dir_mask() == 0 && led_hi_dir_mask() == 0, "aus: Masken 0");

    /* --- Parser: ungueltig laesst Konfiguration unangetastet ----------- */
    fprintf(stderr, "(erwartete Fehlermeldungen des Parsers:)\n");
    const char* bad[] = { "", "3", "8", "ad3", "ad8", "ac8", "d3", "d8", "g4", "x1", "ad", "44", "ac", "c4", "c", 0 };
    for(int i = 0; bad[i]; i++)
        CHECK(led_parse(bad[i]) == -1, "Parser: ungueltige Spezifikation angenommen");
    CHECK(!led_enabled(), "Parser: Fehlversuch darf nichts konfigurieren");

    /* --- Parser + Masken: LOW (nackt / ad / d) ------------------------- */
    CHECK(led_parse("4") == 0 && led_bus() == LED_BUS_LOW && led_pin() == 4, "Parser: '4'");
    CHECK(led_parse("AD7") == 0 && led_bus() == LED_BUS_LOW && led_pin() == 7, "Parser: 'AD7'");
    CHECK(led_parse("d5") == 0 && led_bus() == LED_BUS_LOW && led_pin() == 5, "Parser: 'd5'");
    CHECK(led_dir_mask() == 0x20 && led_hi_dir_mask() == 0, "LOW: nur Low-Masken");
    CHECK(led_val_mask() == 0 && !led_on(), "LOW: Startpegel aus");
    led_set(1);
    CHECK(led_val_mask() == 0x20 && led_on(), "LOW: val folgt Pegel");

    /* --- Heartbeat LOW: Teiler 1, Apply je Wechsel --------------------- */
    napply = 0;
    led_set_apply(count_apply, 0);            /* Registrierung synct einmal */
    CHECK(napply == 1, "LOW: Registrierung ruft Apply einmal");
    for(int i = 0; i < 10; i++) led_tick();
    CHECK(napply == 11, "LOW: Teiler 1 -> 10 Ticks = 10 Apply");

    /* --- HIGH: Masken + Teiler 8 --------------------------------------- */
    CHECK(led_parse("ac2") == 0 && led_bus() == LED_BUS_HIGH && led_pin() == 2, "Parser: 'ac2'");
    CHECK(led_hi_dir_mask() == 0x04 && led_dir_mask() == 0, "HIGH: nur High-Masken");
    napply = 0;
    for(int i = 0; i < 16; i++) led_tick();
    CHECK(napply == 2, "HIGH: Teiler 8 -> 16 Ticks = 2 Apply");

    /* --- GPIO: Teiler 32 ------------------------------------------------ */
    CHECK(led_parse("g3") == 0 && led_bus() == LED_BUS_GPIO && led_pin() == 3, "Parser: 'g3'");
    napply = 0;
    for(int i = 0; i < 64; i++) led_tick();
    CHECK(napply == 2, "GPIO: Teiler 32 -> 64 Ticks = 2 Apply");

    /* --- CBUS (FT232R, experimentell): Maskenbyte + Teiler 1024 --------- */
    CHECK(led_parse("C2") == 0 && led_bus() == LED_BUS_CBUS && led_pin() == 2, "Parser: 'C2'");
    CHECK(led_dir_mask() == 0 && led_hi_dir_mask() == 0, "CBUS: keine Ride-along-Masken");
    CHECK(led_cbus_mask() == 0x40, "CBUS: Maskenbyte aus (nur dir-Nibble)");
    led_set(1);
    CHECK(led_cbus_mask() == 0x44, "CBUS: Maskenbyte an (dir+val)");
    led_set(0);
    napply = 0;
    for(int i = 0; i < 2048; i++) led_tick();
    CHECK(napply == 2, "CBUS: Teiler 1024 -> 2048 Ticks = 2 Apply");

    /* --- Phasen-Muster --------------------------------------------------- */
    led_parse("ad4");
    CHECK(led_cbus_mask() == 0, "LOW: CBUS-Maske 0");
    led_phase(LED_PH_ERASE);
    CHECK(led_on(), "ERASE: Dauer-AN");
    napply = 0; led_pulse(); led_pulse(); led_tick();
    CHECK(napply == 0 && led_on(), "ERASE: Puls/Tick ohne Wirkung");

    led_phase(LED_PH_WRITE);
    CHECK(led_on(), "WRITE: startet AN");
    napply = 0;
    for(int i = 0; i < 4; i++) led_pulse();
    CHECK(napply == 4 && led_on(), "WRITE: Toggle je Puls (4 Pulse -> 4 Apply, Pegel wieder AN)");
    led_tick();
    CHECK(napply == 4, "WRITE: Tick ohne Wirkung (kein Heartbeat in Mustern)");

    led_phase(LED_PH_VERIFY);
    napply = 0;
    for(int i = 0; i < 4; i++) led_pulse();
    CHECK(napply == 2, "VERIFY: Toggle je 2. Puls");

    led_phase(LED_PH_READ);
    napply = 0;
    for(int i = 0; i < 8; i++) led_pulse();
    CHECK(napply == 2, "READ: Toggle je 4. Puls");

    led_phase(LED_PH_DONE);
    CHECK(!led_on(), "DONE: endet dunkel");

    /* --- ERROR rastet ein ------------------------------------------------ */
    led_phase(LED_PH_WRITE);
    led_phase(LED_PH_ERROR);
    CHECK(led_on(), "ERROR: AN");
    led_phase(LED_PH_WRITE); led_phase(LED_PH_DONE);
    CHECK(led_on(), "ERROR: rastet gegen WRITE/DONE ein");
    napply = 0; led_pulse(); led_tick();
    CHECK(napply == 0 && led_on(), "ERROR: Puls/Tick ohne Wirkung");
    led_phase(LED_PH_IDLE);
    CHECK(!led_on(), "IDLE loest die ERROR-Rastung");

    if(fails) { printf("led_test: %d FEHLER\n", fails); return 1; }
    printf("led_test: alle Pruefungen OK\n");
    return 0;
}
