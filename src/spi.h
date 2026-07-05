/* SPI-Transport fuer den AVR-ISP-Programmer. Drei Backends liefern das:
 * MPSSE-SPI (C232HD/FT2232H), Sync-Bitbang (FT232R) und FT4222 HW-SPI. */
#pragma once
#include <stdint.h>

typedef struct SpiXport SpiXport;
struct SpiXport {
    const char* name;
    int  (*open)(SpiXport*, const char* sel, int sck_hz);              /* 0 = ok */
    int  (*xfer4)(SpiXport*, const uint8_t o[4], uint8_t i[4]);        /* SPI 4B rein+raus, flusht */
    void (*out4)(SpiXport*, const uint8_t o[4]);                       /* nur raus, darf puffern */
    void (*flush)(SpiXport*);                                          /* gepufferte out4 rausschieben */
    int  (*read_page)(SpiXport*, const uint8_t* cmd_per_byte, int n,   /* optionaler Batch-Read; */
                      uint8_t* out);                                   /*   NULL -> generisch via xfer4 */
    void (*set_reset)(SpiXport*, int high);                            /* RESET-Pin (0 = im ISP) */
    int  (*calibrate)(SpiXport*);                                      /* Bitbang RD_DELAY-Sweep; NULL = keiner */
    void (*close)(SpiXport*);
    void* ctx;
};
