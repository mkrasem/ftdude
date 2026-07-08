#pragma once
#include <stdint.h>
#include <stddef.h>
/* Datei -> img (Groesse cap, 0xFF vorbelegt). Rueckgabe: hoechste Adresse+1, -1=Fehler. */
long ihex_load(const char* path, uint8_t* img, uint32_t cap);
/* img[0..len) -> Intel-HEX-Datei (16 B/Zeile). 0=ok. */
int  ihex_save(const char* path, const uint8_t* img, uint32_t len);
/* Rohbinaer: Datei -> img (0xFF vorbelegt bis cap). Rueckgabe: gelesene Bytes, -1=Fehler. '-' = stdin. */
long bin_load(const char* path, uint8_t* img, uint32_t cap);
/* img[0..len) -> Rohbinaer-Datei. 0=ok, -1=Fehler. '-' = stdout. */
int  bin_save(const char* path, const uint8_t* img, uint32_t len);
/* Motorola S-Record: Datei -> img (0xFF vorbelegt). Rueckgabe: hoechste Adresse+1, -1=Fehler. */
long srec_load(const char* path, uint8_t* img, uint32_t cap);
/* img[0..len) -> S-Record-Datei (16 B/Zeile, S1/S2/S3 nach Adressbreite). 0=ok. */
int  srec_save(const char* path, const uint8_t* img, uint32_t len);
/* Eingabeformat aus dem Dateiinhalt erraten: 'i'/'s'/'r'. */
char fmt_sniff(const char* path);
/* ELF32 (avr-gcc): PT_LOAD-Segmente an ihre physische Adresse. Nur Eingabe. */
long elf_load(const char* path, uint8_t* img, uint32_t cap);
