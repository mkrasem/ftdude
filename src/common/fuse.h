#pragma once
#include <stdint.h>
/* Fuse-Bytes [lfuse, hfuse, efuse, lock] modellspezifisch dekodieren.
 * Bit-Namen/Positionen/Defaults stammen autoritativ aus den avr-libc-Device-Headern
 * (siehe fuse_table.h). Unbekannte Teile -> Hinweis, Rohwerte bleiben. */
void fuse_decode(const char* part_name, const uint8_t v[4]);
/* Position einer benannten Fuse (z.B. "EESAVE") fuer ein Teil finden.
 * byte: 0=lfuse, 1=hfuse, 2=efuse. Rueckgabe 0=gefunden, -1=unbekannt. Case-insensitive.
 * Deckt lfuse/hfuse/efuse-Bits ab (Lock-Bits nicht -> dafuer -U lock:w). */
int fuse_find_bit(const char* part_name, const char* bit_name, int* byte, int* bit);
