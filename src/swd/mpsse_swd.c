/* MPSSE-GPIO-Backend fuer LGT-SWD (C232HD/FT2232H). 1:1 die bisherigen Primitive:
 * emit -> 0x80, sample -> 0x81, exec -> 0x87 + FT_Read. Verhalten wie vor dem Refactor.
 *
 * Verdrahtung (C232HD -> LGT8F328P, 3,3 V):
 *   ADBUS0 SWC  (orange) -> Target SWC
 *   ADBUS1 SWD  (gelb)   -> Target SWD   (bidirektional)
 *   ADBUS2 RSTN (gruen)  -> Target RESET
 *   3V3 (rot) -> Target VCC   GND (schwarz) -> Target GND */
#include "prog/lgt_swd.h"
#include "ftd2xx.h"
#include "verbose.h"
#include "common/led.h"
#include "ftdi/ftdi.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SWC  0x01
#define SWDb 0x02
#define RSTN 0x04   /* ADBUS2 (gruen) */

typedef struct { FT_HANDLE h; unsigned char cmd[65536]; int clen; int nsamp; } M;
static M m;

static void put(unsigned char c){ if(m.clen < (int)sizeof(m.cmd)) m.cmd[m.clen++] = c; }
static void m_flush(SwdXport* x){ (void)x; DWORD wr=0; if(m.clen){ ftdude_trace("swd-mpsse", '>', m.cmd, m.clen); FT_Write(m.h,m.cmd,(DWORD)m.clen,&wr); m.clen=0; } }
static void m_emit(SwdXport* x, int swc, int swd, int swd_out, int rstn, int rstn_out){
    unsigned char gval=(unsigned char)((swc?SWC:0)|(swd?SWDb:0)|(rstn?RSTN:0));
    unsigned char gdir=(unsigned char)(SWC|(swd_out?SWDb:0)|(rstn_out?RSTN:0));
    led_tick();   /* Aktivitaets-Heartbeat (nur wirksam, wenn LED aktiv) */
    put(0x80); put((unsigned char)(gval | led_val_mask())); put((unsigned char)(gdir | led_dir_mask()));
    if(m.clen > 60000 && m.nsamp == 0) m_flush(x);
}
/* LED-Pegel aktiv nachschieben -- NUR fuers High-Byte (eigenstaendiges
 * 0x82, beruehrt SWC/SWD nicht). Das Low-Byte reitet in jedem emit mit;
 * ein 0x80-Push von hier koennte dagegen mit veralteten Pegeln eine
 * SWC-Flanke einstreuen. */
static void m_led_apply(void* c) {
    (void)c;
    if(led_bus() == LED_BUS_HIGH) { put(0x82); put(led_hi_val_mask()); put(led_hi_dir_mask()); }
}
static void m_sample(SwdXport* x){ (void)x; put(0x81); m.nsamp++; }
static int m_exec(SwdXport* x, uint8_t* bits, int maxbits){
    (void)x; static unsigned char rd[4096]; DWORD wr=0, got=0; int ns=m.nsamp;
    put(0x87);
    ftdude_trace("swd-mpsse", '>', m.cmd, m.clen);
    if(FT_Write(m.h,m.cmd,(DWORD)m.clen,&wr)!=FT_OK){ m.clen=0; m.nsamp=0; return 0; }
    m.clen=0;
    if(ns > (int)sizeof(rd)) ns=(int)sizeof(rd);
    if(FT_Read(m.h, rd, (DWORD)ns, &got)!=FT_OK){ m.nsamp=0; return 0; }
    ftdude_trace("swd-mpsse", '<', rd, (int)got);
    int n=(int)got; if(n>maxbits) n=maxbits;
    for(int i=0;i<n;i++) bits[i]=(rd[i]&SWDb)?1:0;
    m.nsamp=0; return n;
}
static int find_mpsse(void){
    DWORD n=0,i,fl,ty,id,lo; char ser[64],desc[128]; FT_HANDLE hh;
    if(FT_CreateDeviceInfoList(&n)!=FT_OK || n==0){ fprintf(stderr,"ftdude: no FTDI devices\n"); return -1; }
    for(i=0;i<n;i++){
        if(FT_GetDeviceInfoDetail(i,&fl,&ty,&id,&lo,ser,desc,&hh)!=FT_OK) continue;
        if(ty!=FT_DEVICE_2232H && ty!=FT_DEVICE_232H) continue;
        size_t L=strlen(desc); if(ty==FT_DEVICE_2232H && L>=2 && desc[L-1]=='B' && desc[L-2]==' ') continue;
        fprintf(stderr, "MPSSE FTDI: index %lu '%s' (SN '%s')\n",(unsigned long)i,desc,ser); return (int)i;
    }
    fprintf(stderr,"ftdude: no FT2232H/FT232H (MPSSE) found\n"); return -1;
}
static int m_open(SwdXport* x, const char* sel){
    DWORD got=0; unsigned char probe[2];
    int idx = sel && *sel ? atoi(sel) : find_mpsse();
    if(idx<0) return -1;
    if(ftdi_led_check_mpsse(idx)) return -1;
    if(FT_Open(idx,&m.h)!=FT_OK){ fprintf(stderr,"ftdude: FT_Open failed\n"); return -1; }
    FT_SetBitMode(m.h,0x00,FT_BITMODE_RESET); FT_SetBitMode(m.h,0x00,FT_BITMODE_MPSSE);
    FT_SetLatencyTimer(m.h,1); FT_SetUSBParameters(m.h,65536,65536); FT_SetTimeouts(m.h,3000,3000);
    FT_Purge(m.h,FT_PURGE_RX|FT_PURGE_TX);
    put(0xAA); m_flush(x); FT_Read(m.h,probe,2,&got);
    put(0x8A); put(0x97); put(0x8D); put(0x86); put(29); put(0x00);
    led_set_apply(m_led_apply, 0);        /* High-Byte-Anfangszustand in den Puffer */
    m_flush(x);
    return 0;
}
static void m_close(SwdXport* x){ (void)x; if(m.h) FT_Close(m.h); }

void mpsse_swd_bind(SwdXport* x){
    memset(&m,0,sizeof(m));
    x->name="lgt"; x->g_dly=6;
    x->open=m_open; x->emit=m_emit; x->sample=m_sample; x->exec=m_exec; x->flush=m_flush;
    x->nphase=0; x->setphase=0; x->close=m_close; x->ctx=&m;
}
