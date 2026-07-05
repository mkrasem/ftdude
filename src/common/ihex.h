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
