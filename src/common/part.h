#pragma once
#include <stdint.h>
typedef struct { const char* name; uint32_t flash; int page; uint8_t sig[3]; uint32_t eeprom; } Part;
const Part* part_find(const char* name);            /* NULL wenn unbekannt */
const Part* part_find_sig(const uint8_t sig[3]);   /* Teil per Signatur, NULL wenn keins passt */
void part_print_list(void);                        /* alle Teilenamen auf stderr (fuer -p ?) */
