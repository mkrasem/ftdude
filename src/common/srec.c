/* srec.c  -  Motorola-S-Record laden/speichern. Format-Buchstabe 's'
 * (avrdude-kompatibel). Gespiegelt an ihex.c. Datensaetze: S1/S2/S3
 * (16/24/32-Bit-Adresse); Kopf S0, Zaehler S5, Terminator S9/S8/S7. */
#include "ihex.h"
#include <stdio.h>
#include <string.h>

static int shx(char c){ if(c>='0'&&c<='9')return c-'0'; if(c>='a'&&c<='f')return c-'a'+10; if(c>='A'&&c<='F')return c-'A'+10; return -1; }
static int sb2(const char*s,int i){ return (shx(s[i])<<4)|shx(s[i+1]); }

long srec_load(const char* path, uint8_t* img, uint32_t cap) {
    FILE* f = fopen(path, "r");
    char line[600]; uint32_t len = 0;
    if(!f) { fprintf(stderr, "ftdude: cannot open %s\n", path); return -1; }
    memset(img, 0xFF, cap);
    while(fgets(line, sizeof(line), f)) {
        if(line[0] != 'S' && line[0] != 's') continue;
        int abytes;
        switch(line[1]) {                 /* nur Datensaetze */
            case '1': abytes = 2; break;  /* 16-Bit-Adresse */
            case '2': abytes = 3; break;  /* 24-Bit-Adresse */
            case '3': abytes = 4; break;  /* 32-Bit-Adresse */
            default:  continue;           /* S0/S5/S6/S7/S8/S9 ueberspringen */
        }
        int count = sb2(line, 2);         /* folgende Bytes = Adresse + Daten + Pruefsumme */
        int ndata = count - abytes - 1;
        if(ndata < 0) continue;
        uint32_t addr = 0;
        for(int k = 0; k < abytes; k++) addr = (addr << 8) | (uint32_t)sb2(line, 4 + k*2);
        int doff = 4 + abytes*2;
        for(int i = 0; i < ndata; i++) {
            uint32_t a = addr + (uint32_t)i;
            if(a < cap) { img[a] = (uint8_t)sb2(line, doff + i*2); if(a+1 > len) len = a+1; }
        }
    }
    fclose(f);
    return (long)len;
}

/* Eine S-Record-Zeile schreiben. type=Ziffer, abytes=Adressbreite, n Datenbytes.
 * Pruefsumme = Einerkomplement der Summe aus count + Adress- + Datenbytes. */
static void srec_line(FILE* f, int type, int abytes, uint32_t addr, const uint8_t* data, int n) {
    int count = abytes + n + 1;
    int sum = count;
    fprintf(f, "S%d%02X", type, count);
    for(int k = abytes - 1; k >= 0; k--) { uint8_t b = (uint8_t)(addr >> (k*8)); fprintf(f, "%02X", b); sum += b; }
    for(int i = 0; i < n; i++) { fprintf(f, "%02X", data[i]); sum += data[i]; }
    fprintf(f, "%02X\r\n", (uint8_t)(~sum & 0xFF));
}

int srec_save(const char* path, const uint8_t* img, uint32_t len) {
    FILE* f = fopen(path, "wb");
    if(!f) { fprintf(stderr, "ftdude: cannot write %s\n", path); return -1; }
    /* Adressbreite nach Hoechstadresse: S1/S2/S3 mit passendem Terminator S9/S8/S7. */
    int dtype, abytes, tterm;
    uint32_t top = len ? len - 1 : 0;
    if(top <= 0xFFFFu)         { dtype = 1; abytes = 2; tterm = 9; }
    else if(top <= 0xFFFFFFu)  { dtype = 2; abytes = 3; tterm = 8; }
    else                       { dtype = 3; abytes = 4; tterm = 7; }
    { const char* hdr = "ftdude"; srec_line(f, 0, 2, 0, (const uint8_t*)hdr, (int)strlen(hdr)); }  /* S0-Kopf */
    uint32_t nrec = 0;
    for(uint32_t a = 0; a < len; a += 16) {
        int n = (len - a >= 16) ? 16 : (int)(len - a);
        srec_line(f, dtype, abytes, a, img + a, n);
        nrec++;
    }
    srec_line(f, 5, 2, nrec & 0xFFFFu, NULL, 0);   /* S5: Anzahl Datensaetze */
    srec_line(f, tterm, abytes, 0, NULL, 0);       /* Terminator, Startadresse 0 */
    fclose(f);
    return 0;
}
