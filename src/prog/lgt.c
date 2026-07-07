/* LGT8F328P-Programmer: proprietaeres SWD, transport-agnostisch.
 * Protokoll-Sequenzen (Unlock/EEE) sind ein Port aus ft2232_lgtisp; die ~4 HW-
 * Primitive kommen aus einem SwdXport-Backend (MPSSE-GPIO oder FT232R-Bitbang). */
#define _POSIX_C_SOURCE 199309L
#include "prog.h"
#include "prog/lgt_swd.h"
#include "common/util.h"
#include <stdio.h>
#include <string.h>

static SwdXport* X;
static int c_swc, c_swd, c_out, c_rstn, c_rout;   /* aktueller Pin-Zustand */
static int g_detected;
static int g_crack;                                /* 1: Lese-Session per crack() (loescht 1. KB); 0: Voll-Erase-Unlock */
void lgt_set_crack(int c);
void lgt_set_crack(int c) { g_crack = c; }

static void PINS(void) { X->emit(X, c_swc, c_swd, c_out, c_rstn, c_rout); }
static void SWC_LO(void){ c_swc=0; PINS(); }
static void SWC_HI(void){ c_swc=1; PINS(); }
static void SWD_LO(void){ c_swd=0; PINS(); }
static void SWD_HI(void){ c_swd=1; PINS(); }
static void SWD_IN(void){ c_out=0; PINS(); }
static void SWD_OUT(void){ c_out=1; PINS(); }
static void RSTN_LO(void){ c_rstn=0; PINS(); }
static void RSTN_HI(void){ c_rstn=1; PINS(); }
static void RSTN_REL(void){ c_rout=0; PINS(); }   /* RESET hochohmig (Target laeuft) */
static void swd_delay(void){ for(int i=0;i<X->g_dly;i++) PINS(); }
static void SAMP(void){ X->sample(X); }
static void FLUSH(void){ X->flush(X); }

static void SWD_WriteByte(uint8_t start, uint8_t data, uint8_t stop) {
    SWD_OUT();
    if(start) { SWC_LO(); swd_delay(); SWD_LO(); swd_delay(); SWC_HI(); swd_delay(); }
    for(int i = 0; i < 8; i++) { SWC_LO(); if(data & 1) SWD_HI(); else SWD_LO(); swd_delay(); data >>= 1; SWC_HI(); swd_delay(); }
    SWC_LO(); if(stop) SWD_HI(); else SWD_LO(); swd_delay(); SWC_HI(); swd_delay();
}
static void rb_cmd(uint8_t start, uint8_t stop) {
    SWD_OUT();
    if(start) { SWC_LO(); swd_delay(); SWD_LO(); swd_delay(); SWC_HI(); swd_delay(); }
    SWD_IN(); swd_delay(); swd_delay();
    if(X->shin) { SWC_LO(); X->shin(X, 8); }     /* schnell: 8 Bit per HW-Shift, TCK vorher low */
    else { for(int i = 0; i < 8; i++) { SWC_LO(); swd_delay(); SAMP(); SWC_HI(); swd_delay(); } }
    SWD_OUT(); SWC_LO(); if(stop) SWD_HI(); else SWD_LO(); swd_delay(); SWC_HI(); swd_delay();
}
static void swd_read(uint8_t* out, int n) {
    uint8_t bits[8 * 64]; int nb = n > 64 ? 64 : n;
    rb_cmd(1, 0); for(int b = 1; b < nb - 1; b++) rb_cmd(0, 0); rb_cmd(0, 1);
    int got = X->exec(X, bits, 8 * nb);
    for(int b = 0; b < nb; b++) { uint8_t r = 0; for(int i = 0; i < 8; i++) if(b*8+i < got && bits[b*8+i]) r |= (uint8_t)(1u << i); out[b] = r; }
}
static void SWD_Idle(uint8_t cnt) { SWD_OUT(); SWD_HI(); for(int i = 0; i < cnt; i++) { SWC_LO(); swd_delay(); SWC_HI(); swd_delay(); } }
static void SWD_init(void) { c_swc = 1; c_swd = 1; c_out = 1; PINS(); }
static void SWD_ReadSWDID(uint8_t id[4]) { SWD_WriteByte(1, 0xAE, 1); SWD_Idle(4); swd_read(id, 4); SWD_Idle(4); }
static void SWD_ReadGUID(uint8_t g[4])   { SWD_Idle(10); SWD_WriteByte(1, 0xA8, 1); SWD_Idle(4); swd_read(g, 4); SWD_Idle(4); }
static void SWD_SWDEN(void) { SWD_WriteByte(1,0xD0,0);SWD_WriteByte(0,0xAA,0);SWD_WriteByte(0,0x55,0);SWD_WriteByte(0,0xAA,0);SWD_WriteByte(0,0x55,1);SWD_Idle(4); }
static void SWD_UnLock0(void){ SWD_WriteByte(1,0xF0,0);SWD_WriteByte(0,0x54,0);SWD_WriteByte(0,0x51,0);SWD_WriteByte(0,0x4A,0);SWD_WriteByte(0,0x4C,1);SWD_Idle(4);}
static void SWD_UnLock1(void){ SWD_WriteByte(1,0xF0,0);SWD_WriteByte(0,0x00,0);SWD_WriteByte(0,0x00,0);SWD_WriteByte(0,0x00,0);SWD_WriteByte(0,0x00,1);SWD_Idle(4);}
static void SWD_UnLock2(void){ SWD_WriteByte(1,0xF0,0);SWD_WriteByte(0,0x43,0);SWD_WriteByte(0,0x40,0);SWD_WriteByte(0,0x59,0);SWD_WriteByte(0,0x5D,1);SWD_Idle(4);}
static void SWD_EEE_CSEQ(uint8_t ctrl, uint16_t addr) {
    SWD_WriteByte(1, 0xB2, 0);
    SWD_WriteByte(0, (uint8_t)(addr & 0xFF), 0);
    SWD_WriteByte(0, (uint8_t)(((ctrl & 0x3) << 6) | ((addr >> 8) & 0x3F)), 0);
    SWD_WriteByte(0, (uint8_t)(0xC0 | (ctrl >> 2)), 1); SWD_Idle(4);
}
static void SWD_EEE_DSEQ(uint32_t data) {
    SWD_WriteByte(1, 0xB2, 0); SWD_WriteByte(0, (uint8_t)data, 0); SWD_WriteByte(0, (uint8_t)(data>>8), 0);
    SWD_WriteByte(0, (uint8_t)(data>>16), 0); SWD_WriteByte(0, (uint8_t)(data>>24), 1); SWD_Idle(4);
}
/* Leseschutz brechen: loescht die erste Flash-Seite (1 KB, 0x000-0x3FF), Rest bleibt lesbar.
 * Port aus LGTISP crack(). Semi-destruktiv -- nur mit -F/--crack aufrufen. */
static void SWD_Crack(void) {
    SWD_EEE_CSEQ(0x00,1); SWD_EEE_CSEQ(0x98,1); SWD_EEE_CSEQ(0x92,1); FLUSH(); msleep(200);
    SWD_EEE_CSEQ(0x9e,1); FLUSH(); msleep(200);
    SWD_EEE_CSEQ(0x8a,1); FLUSH(); msleep(20);
    SWD_EEE_CSEQ(0x88,1); SWD_EEE_CSEQ(0x00,1); FLUSH();
}
static void SWD_ChipErase(void) {
    SWD_EEE_CSEQ(0x00,1); SWD_EEE_CSEQ(0x98,1); SWD_EEE_CSEQ(0x9a,1); FLUSH(); msleep(200);
    SWD_EEE_CSEQ(0x8a,1); FLUSH(); msleep(20); SWD_EEE_CSEQ(0x88,1); SWD_EEE_CSEQ(0x00,1); FLUSH();
}
static void SWD_EEE_Write(uint32_t data, uint16_t addr) { SWD_EEE_DSEQ(data); SWD_EEE_CSEQ(0x86,addr); SWD_EEE_CSEQ(0xc6,addr); SWD_EEE_CSEQ(0x86,addr); }
static uint32_t SWD_EEE_Read(uint16_t addr) {
    uint8_t d[4]; SWD_EEE_CSEQ(0xc0,addr); SWD_EEE_CSEQ(0xe0,addr); SWD_WriteByte(1,0xaa,1); swd_read(d,4); SWD_Idle(4);
    return (uint32_t)d[0]|((uint32_t)d[1]<<8)|((uint32_t)d[2]<<16)|((uint32_t)d[3]<<24);
}
static void wr_pages(uint32_t byteAddr, const uint8_t* buf, int size) {
    uint16_t a = (uint16_t)(byteAddr / 4);
    SWD_EEE_CSEQ(0x00,a); SWD_EEE_CSEQ(0x84,a); SWD_EEE_CSEQ(0x86,a);
    for(int i = 0; i < size; i += 4) {
        uint32_t w = (uint32_t)buf[i]|((uint32_t)buf[i+1]<<8)|((uint32_t)buf[i+2]<<16)|((uint32_t)buf[i+3]<<24);
        SWD_EEE_Write(w, a); a++;
    }
    SWD_EEE_CSEQ(0x82,(uint16_t)(a-1)); SWD_EEE_CSEQ(0x80,(uint16_t)(a-1)); SWD_EEE_CSEQ(0x00,(uint16_t)(a-1)); FLUSH();
}
static void rd_pages(uint32_t byteAddr, uint8_t* buf, int size) {
    uint16_t a = (uint16_t)(byteAddr / 4); uint32_t data = 0;
    SWD_EEE_CSEQ(0x00, 0x01);
    for(int i = 0; i < size; i++) { if(i % 4 == 0) { data = SWD_EEE_Read(a); a++; } buf[i] = (uint8_t)(data >> (8*(i%4))); }
    SWD_EEE_CSEQ(0x00, 0x01); FLUSH();
}
static uint8_t SWD_UnLock(uint8_t chip_erase) {
    uint8_t swdid[4], flag[2];
    SWD_ReadSWDID(swdid); SWD_SWDEN();
    if(!(swdid[0]==0x3e||swdid[0]==0x3f)) { FLUSH(); return 0; }
    if(swdid[0]==0x3f && !chip_erase) { FLUSH(); return 1; }   /* in-Session bereits offen, kein Erase gewuenscht */
    if(swdid[0]==0x3e) SWD_UnLock0();
    if(chip_erase) SWD_ChipErase(); else SWD_Crack();          /* Voll-Erase vs. crack (1. KB) */
    if(swdid[0]==0x3e) { SWD_UnLock1(); SWD_WriteByte(1,0xb1,0);SWD_WriteByte(0,0x3d,0);SWD_WriteByte(0,0x60,0);SWD_WriteByte(0,0x0c,0);SWD_WriteByte(0,0x00,0);SWD_WriteByte(0,0x0f,1);SWD_Idle(40); SWD_UnLock2(); }
    SWD_Idle(40);
    SWD_WriteByte(1,0xb1,0);SWD_WriteByte(0,0x0c,0);SWD_WriteByte(0,0x00,0);SWD_WriteByte(0,0x17,1);SWD_Idle(40);
    SWD_WriteByte(1,0xa9,1); SWD_Idle(4); swd_read(flag,2); SWD_Idle(4);
    if(flag[1]==0x20) { SWD_WriteByte(1,0xb1,0);SWD_WriteByte(0,0x3d,0);SWD_WriteByte(0,0x20,0);SWD_WriteByte(0,0x0c,0);SWD_WriteByte(0,0x00,0);SWD_WriteByte(0,0x0f,1);SWD_Idle(40); }
    else if(flag[1]==0x60) {} else { FLUSH(); return 0; }
    SWD_WriteByte(1,0xb1,0);SWD_WriteByte(0,0x0d,1);SWD_Idle(2); FLUSH();
    return 1;
}
static void SWD_exit(void) {
    SWD_WriteByte(1,0xb1,0);SWD_WriteByte(0,0x0d,1);SWD_Idle(2);FLUSH();msleep(1);
    SWD_WriteByte(1,0xb1,0);SWD_WriteByte(0,0x0c,1);SWD_Idle(2);SWD_Idle(40);FLUSH();
}

/* Reset-Puls + SWD-Init, dann Lese-Phase per SWDID bestimmen (Bitbang: Sweep).
 * Bis zu 4 Anlaeufe, jeweils mit neuem Reset-Puls -- fuer instabile Transporte (FT4222-GPIO);
 * die stabilen (MPSSE/Bitbang) treffen es meist beim ersten Anlauf. */
static int swd_reset_and_find(uint8_t id[4]) {
    int np = X->nphase ? X->nphase(X) : 1;
    for(int attempt = 0; attempt < 4; attempt++) {
        c_rout = 1; RSTN_HI(); FLUSH(); msleep(20);
        RSTN_LO(); FLUSH(); SWD_init(); SWD_Idle(80); FLUSH();
        for(int ph = 0; ph < np; ph++) {
            if(X->setphase) X->setphase(X, ph);
            SWD_ReadSWDID(id);
            if(id[0] == 0x3e || id[0] == 0x3f) {
                if(np > 1) fprintf(stderr, "SWD read phase = %d\n", ph);
                if(attempt > 0) fprintf(stderr, "SWD detected on attempt %d\n", attempt + 1);
                return 1;
            }
        }
    }
    return 0;
}

static int lgt_open(Programmer* pg, const char* sel, int sck_hz) {
    (void)pg; (void)sck_hz;
    c_swc = c_swd = c_out = c_rstn = 0; c_rout = 1; g_detected = 0;
    if(X->open(X, sel) != 0) return -1;
    fprintf(stderr, "LGT-SWD (%s): bit-banged clock (--sck not applicable)\n", X->name);
    return 0;
}
static int lgt_enter(Programmer* pg) {
    (void)pg; uint8_t id[4];
    if(!swd_reset_and_find(id)) { g_detected = 0; return -1; }
    uint8_t ce = g_crack ? 0 : 1;                              /* crack (Lesen) vs. Voll-Erase (Schreiben) */
    uint8_t pm = SWD_UnLock(ce); if(!pm) pm = SWD_UnLock(ce);
    g_detected = pm ? 1 : 0;
    return pm ? 0 : -1;
}
static int guid_plausible(const uint8_t g[4]) {
    int z = 1, f = 1;
    for(int i = 0; i < 4; i++) { if(g[i] != 0x00) z = 0; if(g[i] != 0xFF) f = 0; }
    return !(z || f);
}
static int lgt_detect(Programmer* pg, uint8_t sig[3]) {
    (void)pg; uint8_t id[4], guid[4];
    int ok = swd_reset_and_find(id);
    sig[0] = 0x1E; sig[1] = 0x95; sig[2] = ok ? 0x0F : 0x00;
    if(ok) {
        fprintf(stderr, "LGT SWDID: %02X %02X %02X %02X (%s)\n", id[0], id[1], id[2], id[3],
                id[0] == 0x3F ? "unlocked" : "locked");
        SWD_SWDEN();
        SWD_ReadGUID(guid);                            /* GUID ist lock-unabhaengig lesbar (kein Unlock noetig) */
        if(guid_plausible(guid))
            fprintf(stderr, "LGT GUID : %02X %02X %02X %02X\n", guid[0], guid[1], guid[2], guid[3]);
        else
            fprintf(stderr, "LGT GUID : not readable (unexpected response)\n");
    }
    RSTN_HI(); PINS(); RSTN_REL(); FLUSH();
    return ok ? 0 : -1;
}
static void lgt_read_sig(Programmer* pg, uint8_t sig[3]) { (void)pg; sig[0]=0x1E; sig[1]=0x95; sig[2]=g_detected?0x0F:0x00; }
static void lgt_chip_erase(Programmer* pg) { (void)pg; }
static void lgt_write_page(Programmer* pg, uint32_t addr, const uint8_t* buf, int n) { (void)pg; wr_pages(addr, buf, n); }
static void lgt_read_page(Programmer* pg, uint32_t addr, uint8_t* buf, int n) { (void)pg; rd_pages(addr, buf, n); }
static void lgt_leave(Programmer* pg) { (void)pg; SWD_exit(); RSTN_HI(); PINS(); RSTN_REL(); FLUSH(); }
static void lgt_close(Programmer* pg) { (void)pg; X->close(X); }

static void lgt_fill(Programmer* pg) {
    pg->name = X->name; pg->ctx = 0;
    pg->open = lgt_open; pg->enter = lgt_enter; pg->read_sig = lgt_read_sig; pg->chip_erase = lgt_chip_erase;
    pg->detect = lgt_detect;
    pg->write_page = lgt_write_page; pg->read_page = lgt_read_page; pg->leave = lgt_leave; pg->close = lgt_close;
    pg->read_fuses = 0; pg->write_fuse = 0;
}

static SwdXport g_xp;
void lgt_bind(Programmer* pg) {      /* -c lgt : MPSSE-GPIO (C232HD/FT2232H) */
    memset(&g_xp, 0, sizeof(g_xp)); mpsse_swd_bind(&g_xp); X = &g_xp; lgt_fill(pg);
}
void lgtfast_bind(Programmer* pg) {  /* -c lgtfast : MPSSE GPIO-Writes + Shift-Reads (schnell; AD1+AD2 gebrueckt, RESET auf AD3) */
    memset(&g_xp, 0, sizeof(g_xp)); mpsse_fast_swd_bind(&g_xp); X = &g_xp; lgt_fill(pg);
}
void lgt232r_bind(Programmer* pg) {  /* -c lgt232r : FT232R Sync-Bitbang */
    memset(&g_xp, 0, sizeof(g_xp)); bitbang_swd_bind(&g_xp); X = &g_xp; lgt_fill(pg);
}
void lgt4222_bind(Programmer* pg) {  /* -c lgt4222 : FT4222 GPIO-Bitbang (langsam) */
    memset(&g_xp, 0, sizeof(g_xp)); ft4222_swd_bind(&g_xp); X = &g_xp; lgt_fill(pg);
}
