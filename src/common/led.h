/* led.h  -  Optionale Status-LED an einem freien ADBUS-Pin (AD4..AD7).
 *
 * Erster Ausbau: MPSSE-Low-Byte-Pfad. Das LED-Bit wird in jedes
 * "Set Data Bits Low Byte"-Kommando (0x80) der MPSSE-Backends eingewebt --
 * als Richtungsbit (Pin = Ausgang) und als Wertbit (an/aus). Zusaetzlich
 * schaltet jeder Low-Byte-Write die LED um (Aktivitaets-Heartbeat): auf dem
 * bit-gebangten LGT-SWD-Pfad blinkt sie dadurch sichtbar waehrend Zugriffen.
 *
 * OHNE --led ist die LED deaktiviert (Maske 0); der ausgegebene Bytestrom
 * bleibt dann byteidentisch zum Build ohne dieses Feature.
 *
 * Gilt fuer die MPSSE-Transporte (FT232H/FT2232H/FT4232H/FT2232D). ACBUS-
 * High-Byte, FT232R-Sync-Bitbang und die FT4222-GPIO-API folgen als eigene
 * Ausbaustufen (siehe README, Abschnitt Status LED).
 */
#ifndef FTDUDE_LED_H
#define FTDUDE_LED_H

/* LED auf einen ADBUS-Pin legen. pin 4..7 aktiviert sie; jeder andere Wert
 * (auch <0) deaktiviert sie. */
void led_config(int adbus_pin);

/* 1, wenn eine LED konfiguriert ist, sonst 0. */
int led_enabled(void);

/* Richtungsmaske: in gdir einODERn, macht den LED-Pin zum Ausgang. 0 wenn aus. */
unsigned char led_dir_mask(void);

/* Wertmaske: in das Wert-Byte einODERn. Liefert die Maske, wenn die LED an ist,
 * sonst 0. */
unsigned char led_val_mask(void);

/* LED-Zustand setzen bzw. umschalten. Wirkt beim naechsten Low-Byte-Write. */
void led_set(int on);
void led_toggle(void);

#endif /* FTDUDE_LED_H */
