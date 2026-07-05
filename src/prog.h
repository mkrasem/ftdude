/* Programmer-Interface: flash.c ruft nur diese Vtable (programmer-agnostisch). */
#pragma once
#include <stdint.h>

typedef struct Programmer Programmer;
struct Programmer {
    const char* name;
    int  (*open)(Programmer*, const char* port, int sck_hz);           /* 0 = ok */
    int  (*enter)(Programmer*);                                        /* Prog-Mode betreten (+Kalibrierung) */
    void (*read_sig)(Programmer*, uint8_t sig[3]);
    int  (*detect)(Programmer*, uint8_t sig[3]);           /* optional: ID zerstoerungsfrei lesen; NULL = via enter */
    void (*chip_erase)(Programmer*);
    void (*write_page)(Programmer*, uint32_t byte_addr, const uint8_t* buf, int n);
    void (*read_page)(Programmer*, uint32_t byte_addr, uint8_t* buf, int n);
    void (*read_fuses)(Programmer*, uint8_t out[4]);        /* optional: [lfuse,hfuse,efuse,lock]; NULL = n/a */
    void (*write_fuse)(Programmer*, char which, uint8_t v); /* optional: 'l','h','e','k'(lock); NULL = n/a */
    void (*read_eeprom)(Programmer*, uint32_t addr, uint8_t* buf, int n);        /* optional: NULL = n/a */
    void (*write_eeprom)(Programmer*, uint32_t addr, const uint8_t* buf, int n); /* optional: NULL = n/a */
    void (*leave)(Programmer*);
    void (*close)(Programmer*);
    void* ctx;
};
