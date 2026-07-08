/* MPSSE-Backend fuer LGT-SWD mit HW-Shift-Read (schnell). Portiert aus dem an
 * Hardware verifizierten ft2232_lgtisp_fast v1.1.1.
 *
 * Schreiben bleibt GPIO-Bitbang (emit -> 0x80) wie im Standard-lgt-Backend; das
 * LESEN nutzt die MPSSE-Shift-Engine: shin() taktet 8 Bit in EINEM Kommando
 * (0x2E/0x2A) statt 0x81 je Bit -> deutlich weniger USB-Verkehr, schnelleres
 * Verify. Die Schreib-/Framing-Wellenform ist unveraendert (der Chip empfaengt
 * Kommandos also identisch); nur der Lese-Rueckweg ist beschleunigt.
 *
 * ANDERE VERDRAHTUNG als -c lgt: Der MPSSE-Shift-In tastet TDI (ADBUS2), nicht
 * ADBUS1. Die SWD-Datenleitung muss daher an ADBUS1 UND ADBUS2 (zusammen-
 * gebrueckt) liegen; RESET wandert auf ADBUS3. Kein Serienwiderstand.
 *
 * Verdrahtung (C232HD -> LGT8F328P, 3,3 V):
 *   ADBUS0  SWC  (orange) -> Target SWC
 *   ADBUS1  SWD  (gelb)  --+
 *   ADBUS2  SWD  (gruen) --+--> Target SWD   (beide zusammen, KEIN Widerstand)
 *   ADBUS3  RSTN (braun)  -> Target RESET
 *   3V3 (rot) -> Target VCC     GND (schwarz) -> Target GND
 *
 * ADBUS1 treibt (Writes/Framing), ADBUS2 wird nie getrieben und tastet den
 * gebrueckten Knoten. 2-Phase-Clocking; die Leseflanke (0x2E/-ve bzw. 0x2A/+ve)
 * waehlt die Phasen-Mechanik (nphase=2) beim SWDID-Erkennen. */
#include "prog/lgt_swd.h"
#include "ftd2xx.h"
#include "ftdi/ftdi_compat.h"
#include "verbose.h"
#include "common/led.h"
#include "ftdi/ftdi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SWC   0x01   /* ADBUS0 */
#define SWDb  0x02   /* ADBUS1 - GPIO-Treiber (Writes/Framing) */
/* ADBUS2 (0x04) = TDI-Sense, nie getrieben (folgt dem gebrueckten SWD-Knoten) */
#define RSTN  0x08   /* ADBUS3 */

#define DIV_DEFAULT 150   /* ~200 kHz Shift-Takt (2-Phase); Kante ~90 (darunter kein Tune-Hit). */

typedef struct { FT_HANDLE h; unsigned char cmd[65536]; int clen; int nbytes; unsigned char edge; } MF;
static MF mf;

static void put(unsigned char c){ if(mf.clen < (int)sizeof(mf.cmd)) mf.cmd[mf.clen++] = c; }
static void mf_flush(SwdXport* x){ (void)x; DWORD wr=0; if(mf.clen){ ftdude_trace("swd-mpssef", '>', mf.cmd, mf.clen); FT_Write(mf.h,mf.cmd,(DWORD)mf.clen,&wr); mf.clen=0; } }
static void mf_emit(SwdXport* x, int swc, int swd, int swd_out, int rstn, int rstn_out){
    unsigned char gval=(unsigned char)((swc?SWC:0)|(swd?SWDb:0)|(rstn?RSTN:0));
    unsigned char gdir=(unsigned char)(SWC|(swd_out?SWDb:0)|(rstn_out?RSTN:0));   /* ADBUS2 nie Ausgang */
    led_tick();   /* Aktivitaets-Heartbeat (nur wirksam, wenn LED aktiv) */
    put(0x80); put((unsigned char)(gval | led_val_mask())); put((unsigned char)(gdir | led_dir_mask()));
    if(mf.clen > 60000 && mf.nbytes == 0) mf_flush(x);
}
/* LED-Pegel aktiv nachschieben -- NUR fuers High-Byte (siehe mpsse_swd.c). */
static void mf_led_apply(void* c) {
    (void)c;
    if(led_bus() == LED_BUS_HIGH) { put(0x82); put(led_hi_val_mask()); put(led_hi_dir_mask()); }
}
static void mf_sample(SwdXport* x){ (void)x; }   /* ungenutzt: rb_cmd nimmt shin, wenn vorhanden */
static void mf_shin(SwdXport* x, int nbits){ (void)x;
    if(nbits < 1) nbits = 1;
    if(nbits > 8) nbits = 8;
    put(mf.edge); put((unsigned char)(nbits - 1));   /* 1 Kommando -> 1 Antwortbyte, LSB-first */
    mf.nbytes++;
}
static int mf_exec(SwdXport* x, uint8_t* bits, int maxbits){
    (void)x; static unsigned char rd[4096]; DWORD wr=0, got=0; int nb=mf.nbytes;
    put(0x87);   /* Send Immediate */
    ftdude_trace("swd-mpssef", '>', mf.cmd, mf.clen);
    if(FT_Write(mf.h,mf.cmd,(DWORD)mf.clen,&wr)!=FT_OK){ mf.clen=0; mf.nbytes=0; return 0; }
    mf.clen=0;
    if(nb > (int)sizeof(rd)) nb=(int)sizeof(rd);
    if(FT_Read(mf.h, rd, (DWORD)nb, &got)!=FT_OK){ mf.nbytes=0; return 0; }
    ftdude_trace("swd-mpssef", '<', rd, (int)got);
    int nout=0;                                       /* jedes Antwortbyte -> 8 Bit (LSB-first) */
    for(int j=0;j<(int)got;j++) for(int i=0;i<8;i++){ if(nout<maxbits) bits[nout]=(unsigned char)((rd[j]>>i)&1); nout++; }
    mf.nbytes=0; return nout;
}
static int  mf_nphase(SwdXport* x){ (void)x; return 2; }                              /* 2 Leseflanken */
static void mf_setphase(SwdXport* x, int ph){ (void)x; mf.edge = ph ? 0x2A : 0x2E; }   /* +ve : -ve */

static int find_mpsse(void){
    DWORD n=0,i,fl,ty,id,lo; char ser[64],desc[128]; FT_HANDLE hh;
    if(FT_CreateDeviceInfoList(&n)!=FT_OK || n==0){ fprintf(stderr,"ftdude: no FTDI devices\n"); return -1; }
    for(i=0;i<n;i++){
        if(FT_GetDeviceInfoDetail(i,&fl,&ty,&id,&lo,ser,desc,&hh)!=FT_OK) continue;
        if(!FTDUDE_IS_MPSSE_TYPE(ty)) continue;
        size_t L=strlen(desc); if(ty==FT_DEVICE_2232H && L>=2 && desc[L-1]=='B' && desc[L-2]==' ') continue;
        fprintf(stderr, "MPSSE FTDI: index %lu '%s' (SN '%s')\n",(unsigned long)i,desc,ser); return (int)i;
    }
    fprintf(stderr,"ftdude: no MPSSE-capable FTDI found\n"); return -1;
}
static int mf_open(SwdXport* x, const char* sel){
    DWORD got=0; unsigned char probe[2]; int div=DIV_DEFAULT;
    int idx = sel && *sel ? atoi(sel) : find_mpsse();
    if(idx<0) return -1;
    if(ftdi_led_check_mpsse(idx)) return -1;
    if(FT_Open(idx,&mf.h)!=FT_OK){ fprintf(stderr,"ftdude: FT_Open failed\n"); return -1; }
    FT_SetBitMode(mf.h,0x00,FT_BITMODE_RESET); FT_SetBitMode(mf.h,0x00,FT_BITMODE_MPSSE);
    FT_SetLatencyTimer(mf.h,1); FT_SetUSBParameters(mf.h,65536,65536); FT_SetTimeouts(mf.h,3000,3000);
    FT_Purge(mf.h,FT_PURGE_RX|FT_PURGE_TX);
    put(0xAA); mf_flush(x); FT_Read(mf.h,probe,2,&got);   /* MPSSE-Sync */
    put(0x8A); put(0x97); put(0x8D);                      /* /5 aus, adaptive aus, 3-Phase AUS (2-Phase) */
    put(0x86); put((unsigned char)(div & 0xFF)); put((unsigned char)((div>>8) & 0xFF));   /* Shift-Teiler */
    led_set_apply(mf_led_apply, 0);       /* High-Byte-Anfangszustand in den Puffer */
    mf_flush(x);
    return 0;
}
static void mf_close(SwdXport* x){ (void)x; if(mf.h) FT_Close(mf.h); }

void mpsse_fast_swd_bind(SwdXport* x){
    memset(&mf,0,sizeof(mf)); mf.edge = 0x2E;
    x->name="lgtfast"; x->g_dly=2;
    x->open=mf_open; x->emit=mf_emit; x->sample=mf_sample; x->exec=mf_exec; x->flush=mf_flush;
    x->shin=mf_shin; x->nphase=mf_nphase; x->setphase=mf_setphase; x->close=mf_close; x->ctx=&mf;
}
