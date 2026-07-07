/* SWD-Transport fuer den LGT-Programmer. Zwei Backends liefern die ~4 Primitive:
 * MPSSE-GPIO (C232HD/FT2232H) und FT232R Sync-Bitbang (mit FT_SetBitMode-Turnaround). */
#pragma once
#include <stdint.h>

typedef struct SwdXport SwdXport;
struct SwdXport {
    const char* name;
    int g_dly;                                    /* Bit-Delay (Backend-Default) */
    int  (*open)(SwdXport*, const char* sel);     /* 0 = ok */
    void (*emit)(SwdXport*, int swc, int swd, int swd_out, int rstn, int rstn_out); /* ein Waveform-Punkt */
    void (*sample)(SwdXport*);                     /* SWD-Eingang hier abtasten */
    int  (*exec)(SwdXport*, uint8_t* bits, int maxbits);  /* flush + gesampelte Bits (0/1); Rueckgabe Anzahl */
    void (*flush)(SwdXport*);                       /* flush ohne Lesen */
    void (*shin)(SwdXport*, int nbits);             /* optional: HW-Shift-Read von nbits Bit in EINEM Kommando
                                                       (statt sample je Bit). NULL -> Protokoll nutzt emit/sample. */
    int  (*nphase)(SwdXport*);                      /* Anzahl Lese-Phasen (MPSSE:1, Bitbang:4); NULL=1 */
    void (*setphase)(SwdXport*, int);               /* Lese-Phase waehlen; NULL=keine */
    void (*close)(SwdXport*);
    void* ctx;
};

void mpsse_swd_bind(SwdXport*);      /* C232HD/FT2232H MPSSE-GPIO */
void mpsse_fast_swd_bind(SwdXport*); /* C232HD/FT2232H MPSSE: GPIO-Writes + Shift-Reads (schnell) */
void bitbang_swd_bind(SwdXport*);    /* FT232R Sync-Bitbang */
void ft4222_swd_bind(SwdXport*);     /* FT4222 GPIO-Bitbang (langsam) */
