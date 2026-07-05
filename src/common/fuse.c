#include "fuse.h"
#include "fuse_table.h"
#include <stdio.h>
#include <string.h>
#include <ctype.h>

static int ieq(const char* a, const char* b) {          /* case-insensitiver Vergleich (portabel) */
    for(; *a && *b; a++, b++)
        if(toupper((unsigned char)*a) != toupper((unsigned char)*b)) return 0;
    return *a == *b;
}

static const FuseLayout* find_layout(const char* name) {
    for(int i = 0; i < fuse_by_name_n; i++)
        if(!strcmp(fuse_by_name[i].name, name)) return &fuse_layouts[fuse_by_name[i].layout];
    return 0;
}

int fuse_find_bit(const char* part_name, const char* bit_name, int* byte, int* bit) {
    const FuseLayout* L = find_layout(part_name);
    if(!L) return -1;
    for(int i = 0; i < L->nbits; i++)
        if(ieq(L->bits[i].name, bit_name)) { *byte = L->bits[i].byte; *bit = L->bits[i].bit; return 0; }
    return -1;
}

void fuse_decode(const char* part_name, const uint8_t v[4]) {
    const FuseLayout* L = find_layout(part_name);
    if(!L) { fprintf(stderr, "    (no fuse bit map for '%s' -- raw values above)\n", part_name); return; }
    static const char* bn[3] = {"lfuse", "hfuse", "efuse"};
    fprintf(stderr, "    (active-low: 0 = programmed = feature ON/selected; default shown for compare)\n");
    for(int by = 0; by < L->nbytes; by++) {
        fprintf(stderr, "    %s = 0x%02X  (default 0x%02X)\n", bn[by], v[by], L->deflt[by]);
        int shown = 0;
        for(int i = 0; i < L->nbits; i++) if(L->bits[i].byte == by) {
            if(shown % 4 == 0) fprintf(stderr, "      ");
            int bit = (v[by] >> L->bits[i].bit) & 1;
            fprintf(stderr, "%-9s=%d   ", L->bits[i].name, bit);          /* 4 nebeneinander */
            if(++shown % 4 == 0) fprintf(stderr, "\n");
        }
        if(shown % 4 != 0) fprintf(stderr, "\n");
    }
    if(L->nbytes < 3) fprintf(stderr, "    efuse: (this part has no extended fuse)\n");
    unsigned lk = v[3];
    fprintf(stderr, "    lock  = 0x%02X", lk);
    if((lk & 0x03) != 0x03) fprintf(stderr, "   -> LB LOCKED (flash programming/verify restricted)");
    fprintf(stderr, "\n");
}
