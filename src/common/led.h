/* led.h  -  Optionale Status-LED an einem freien Pin des aktiven Transports.
 *
 * Ausbaustufen:
 *   1.8.0-alpha.1  MPSSE-Low-Byte (ADBUS AD4..AD7)
 *   1.8.0-alpha.7  MPSSE-High-Byte (ACBUS AC0..AC7), FT232R-Sync-Bitbang
 *                  (D4..D7) und FT4222-GPIO (G0..G3)
 *   1.8.0-alpha.8  Phasen-Muster (Erase/Write/Verify/Read) ueber den
 *                  set_led-Hook der Flash-Schicht (siehe flash.h)
 *   1.8.0-alpha.9  FT232R-CBUS (C0..C3) via CBUS-Bitbang -- EXPERIMENTELL,
 *                  Koexistenz mit Sync-Bitbang ist bank-offen (s. led.c)
 *
 * Mechanik: Zwei Wege bringen den Pegel auf den Pin.
 *   1. Ride-along: Die Backends ODERn led_*_mask() in jedes ohnehin
 *      gesendete Pin-Kommando ein (MPSSE 0x80, Bitbang-Wellenform-Byte).
 *      Kostet nichts und haelt den Pegel konsistent.
 *   2. Apply-Callback: Das Backend registriert mit led_set_apply() eine
 *      Funktion, die den aktuellen Pegel aktiv nachschiebt (0x82 fuers
 *      High-Byte, FT4222_GPIO_Write, 0x80 auf dem ISP-Pfad). Noetig, wo
 *      kein Ride-along-Kommando flieszt (ISP-Paging) oder der Bus ein
 *      eigenes Kommando braucht. Wird nur bei Zustandswechseln gerufen.
 *
 * OHNE --led ist alles deaktiviert: Masken = 0, Ticks/Pulse/Phasen
 * wirkungslos, der Apply-Callback wird nie gerufen -- der ausgegebene
 * Bytestrom bleibt byteidentisch zum Build ohne dieses Feature.
 */
#ifndef FTDUDE_LED_H
#define FTDUDE_LED_H

/* Bus, auf dem die LED haengt. LOW deckt das MPSSE-Low-Byte (ADBUS) UND
 * das FT232R-Sync-Bitbang-Byte ab (gleiches Konzept: Bit 4..7 des
 * niederwertigen Ports). */
typedef enum { LED_BUS_NONE = 0, LED_BUS_LOW, LED_BUS_HIGH, LED_BUS_GPIO,
               LED_BUS_CBUS } LedBus;

/* Muster-Phasen; Werte identisch zu FLASH_PH_* (flash.h). */
typedef enum { LED_PH_IDLE = 0, LED_PH_ERASE, LED_PH_WRITE, LED_PH_VERIFY,
               LED_PH_READ, LED_PH_DONE, LED_PH_ERROR } LedPhase;

/* CLI-Spezifikation parsen: "4".."7" / "ad4".."ad7" / "d4".."d7" (Low-Byte
 * bzw. FT232R-Bitbang), "ac0".."ac7" (MPSSE-High-Byte), "g0".."g3"
 * (FT4222-GPIO), "c0".."c3" (FT232R-CBUS, experimentell).
 * 0 = ok, -1 = ungueltig (Meldung auf stderr). */
int    led_parse(const char* spec);
LedBus led_bus(void);
int    led_pin(void);       /* Pin-Nummer im jeweiligen Bus; -1 wenn aus */
int    led_enabled(void);   /* 1, wenn eine LED konfiguriert ist */
int    led_on(void);        /* aktueller Soll-Pegel (nur wenn konfiguriert) */

/* Ride-along-Masken: liefern nur dann != 0, wenn die LED auf dem
 * jeweiligen Bus liegt. dir = Pin als Ausgang, val = aktueller Pegel. */
unsigned char led_dir_mask(void);      /* LOW  (MPSSE 0x80 / Bitbang)   */
unsigned char led_val_mask(void);
unsigned char led_hi_dir_mask(void);   /* HIGH (MPSSE 0x82, nur ACBUS)  */
unsigned char led_hi_val_mask(void);

/* CBUS-Maskenbyte (FT232R, experimentell): oberes Nibble = Richtung (Pin
 * als Ausgang), unteres Nibble = Pegel -- direkt verwendbar fuer
 * FT_SetBitMode(.., FT_BITMODE_CBUS_BITBANG). 0, wenn die LED nicht auf
 * dem CBUS liegt. */
unsigned char led_cbus_mask(void);

/* Apply-Callback registrieren (vom aktiven Backend bei open()). Bei
 * konfigurierter LED wird er sofort einmal gerufen (Anfangszustand auf
 * die Hardware) und danach bei jedem Zustandswechsel. fn = 0 meldet ab. */
void led_set_apply(void (*fn)(void* ctx), void* ctx);

/* Aktivitaets-Tick aus den Backends (je Transfer/Emit). Wirkt nur in der
 * IDLE-Phase als Heartbeat; je Bus dezimiert, weil ACBUS/GPIO pro Wechsel
 * ein eigenes Kommando bzw. einen USB-Transfer kosten (Teiler s. led.c). */
void led_tick(void);

/* Phasen-Muster: Phase setzen bzw. einen Fortschritts-Puls melden (eine
 * Flash-Page / ein EEPROM-Chunk). Muster siehe led.c-Kopf. ERROR rastet
 * ein und wird nur durch LED_PH_IDLE wieder geloest. */
void led_phase(int ph);
void led_pulse(void);

/* Pegel direkt setzen/umschalten (ohne Apply; Ride-along nimmt ihn beim
 * naechsten Pin-Kommando mit). */
void led_set(int on);
void led_toggle(void);

#endif /* FTDUDE_LED_H */
