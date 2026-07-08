#include "ihex.h"
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <io.h>
#include <fcntl.h>
#endif

static int hx(char c){ if(c>='0'&&c<='9')return c-'0'; if(c>='a'&&c<='f')return c-'a'+10; if(c>='A'&&c<='F')return c-'A'+10; return -1; }
static int b2(const char*s,int i){ return (hx(s[i])<<4)|hx(s[i+1]); }

long ihex_load(const char* path, uint8_t* img, uint32_t cap) {
    FILE* f = fopen(path, "r");
    char line[600]; uint32_t base = 0, len = 0;
    if(!f) { fprintf(stderr, "ftdude: cannot open %s\n", path); return -1; }
    memset(img, 0xFF, cap);
    while(fgets(line, sizeof(line), f)) {
        int n, addr, type, i;
        if(line[0] != ':') continue;
        n = b2(line,1); addr = (b2(line,3)<<8)|b2(line,5); type = b2(line,7);
        if(type == 0x01) break;
        if(type == 0x04) { base = ((uint32_t)((b2(line,9)<<8)|b2(line,11))) << 16; continue; }
        if(type != 0x00) continue;
        for(i = 0; i < n; i++) {
            uint32_t a = base + (uint32_t)addr + (uint32_t)i;
            if(a < cap) { img[a] = (uint8_t)b2(line, 9+i*2); if(a+1 > len) len = a+1; }
        }
    }
    fclose(f);
    return (long)len;
}

int ihex_save(const char* path, const uint8_t* img, uint32_t len) {
    FILE* f = fopen(path, "wb"); uint32_t a; int i, sum;
    if(!f) { fprintf(stderr, "ftdude: cannot write %s\n", path); return -1; }
    for(a = 0; a < len; a += 16) {
        int n = (len - a >= 16) ? 16 : (int)(len - a);
        fprintf(f, ":%02X%04X00", n, a & 0xFFFF);
        sum = n + ((a>>8)&0xFF) + (a&0xFF);
        for(i = 0; i < n; i++) { fprintf(f, "%02X", img[a+i]); sum += img[a+i]; }
        fprintf(f, "%02X\r\n", (uint8_t)(-sum));
    }
    fprintf(f, ":00000001FF\r\n");
    fclose(f);
    return 0;
}

long bin_load(const char* path, uint8_t* img, uint32_t cap) {
    FILE* f;
    if(!strcmp(path, "-")) {
#ifdef _WIN32
        _setmode(_fileno(stdin), _O_BINARY);
#endif
        f = stdin;
    } else {
        f = fopen(path, "rb");
        if(!f) { fprintf(stderr, "ftdude: cannot open %s\n", path); return -1; }
    }
    memset(img, 0xFF, cap);
    size_t n = fread(img, 1, cap, f);
    if(f != stdin) fclose(f);
    return (long)n;
}

int bin_save(const char* path, const uint8_t* img, uint32_t len) {
    FILE* f;
    if(!strcmp(path, "-")) {
#ifdef _WIN32
        _setmode(_fileno(stdout), _O_BINARY);
#endif
        f = stdout;
    } else {
        f = fopen(path, "wb");
        if(!f) { fprintf(stderr, "ftdude: cannot write %s\n", path); return -1; }
    }
    size_t n = fwrite(img, 1, len, f);
    if(f != stdout) fclose(f);
    return n == len ? 0 : -1;
}

/* Format aus Dateiinhalt erraten (Auto-Erkennung des Eingabeformats):
 * ':' -> Intel-HEX, 'S'+Ziffer -> S-Record, sonst roh/binaer. */
char fmt_sniff(const char* path) {
    FILE* f = fopen(path, "rb");
    if(!f) return 'i';                 /* Fehler faellt im eigentlichen Loader auf */
    unsigned char mg[4] = {0};
    if(fread(mg, 1, 4, f) == 4 && mg[0]==0x7F && mg[1]=='E' && mg[2]=='L' && mg[3]=='F') { fclose(f); return 'e'; }
    fseek(f, 0, SEEK_SET);   /* zurueck fuer die Textformat-Erkennung */
    int c;
    do { c = fgetc(f); } while(c==' '||c=='\t'||c=='\r'||c=='\n');   /* fuehrende Leerzeichen */
    char r = 'r';
    if(c == ':') { if(hx(fgetc(f)) >= 0) r = 'i'; }                    /* Intel-HEX: ':' + Hex */
    else if(c=='S' || c=='s') { int d=fgetc(f); if(d>='0'&&d<='9' && hx(fgetc(f))>=0) r = 's'; }
    fclose(f);
    return r;
}
