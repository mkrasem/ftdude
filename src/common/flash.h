#pragma once
#include "prog.h"
#include "part.h"
/* Alle drucken Fortschritt. Rueckgabe: 0=ok, >0 = abweichende Bytes, -1=Fehler. */
int flash_write(Programmer* pg, const Part* part, const uint8_t* img, uint32_t len,
                int verify, int force, int autop, int no_erase);
int flash_read(Programmer* pg, const Part* part, uint8_t* out, int autop);   /* Rueckgabe: gelesene Bytes, -1=Fehler */
int flash_verify(Programmer* pg, const Part* part, const uint8_t* img, uint32_t len, int autop);
/* EEPROM (byte-adressiert; kein Chip-Erase beim Schreiben). Rueckgabe wie oben;
 * read gibt die gelesene Bytezahl (= part->eeprom) zurueck. */
int eeprom_write(Programmer* pg, const Part* part, const uint8_t* img, uint32_t len, int verify, int autop);
int eeprom_read(Programmer* pg, const Part* part, uint8_t* out, int autop);
int eeprom_verify(Programmer* pg, const Part* part, const uint8_t* img, uint32_t len, int autop);
void flash_set_progress(int on);   /* --progress: Fortschrittsbalken auf stderr */
