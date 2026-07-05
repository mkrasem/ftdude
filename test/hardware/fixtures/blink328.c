/* ftdude HW-Test: blinkt die Nano-Onboard-LED (PB5 / D13) im Sekundentakt.
 * Nur zum sichtbaren Beleg, dass Flash-Write korrekt lief. */
#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#include <avr/io.h>
#include <util/delay.h>
int main(void) {
    DDRB |= (1 << PB5);
    for(;;) { PORTB ^= (1 << PB5); _delay_ms(500); }
}
