/* elf.c  -  ELF32 laden (Format 'e'). Liest die PT_LOAD-Segmente eines
 * ELF32-Little-Endian-Objekts (avr-gcc-Ausgabe) an ihre physische Adresse
 * (p_paddr = Flash-LMA). Nur Eingabe -- ELF-Ausgabe gibt es nicht.
 *
 * Bewusst schlank (kein libelf): Datei in Puffer lesen, Header + Program-Header
 * von Hand parsen. Deckt die uebliche avr-gcc/-ld-Ausgabe fuer AVR und LGT ab. */
#include "ihex.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static uint16_t rd16(const uint8_t* p){ return (uint16_t)(p[0] | (p[1] << 8)); }
static uint32_t rd32(const uint8_t* p){
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

long elf_load(const char* path, uint8_t* img, uint32_t cap) {
    FILE* f = fopen(path, "rb");
    if(!f) { fprintf(stderr, "ftdude: cannot open %s\n", path); return -1; }
    fseek(f, 0, SEEK_END); long fsz = ftell(f); fseek(f, 0, SEEK_SET);
    if(fsz < 52) { fclose(f); fprintf(stderr, "ftdude: %s: too small for ELF\n", path); return -1; }
    uint8_t* fb = (uint8_t*)malloc((size_t)fsz);
    if(!fb) { fclose(f); return -1; }
    if(fread(fb, 1, (size_t)fsz, f) != (size_t)fsz) { free(fb); fclose(f); return -1; }
    fclose(f);

    /* Header pruefen: Magic, ELFCLASS32 (e_ident[4]=1), ELFDATA2LSB (e_ident[5]=1). */
    if(!(fb[0] == 0x7F && fb[1] == 'E' && fb[2] == 'L' && fb[3] == 'F')) {
        free(fb); fprintf(stderr, "ftdude: %s: not an ELF file\n", path); return -1;
    }
    if(fb[4] != 1 || fb[5] != 1) {
        free(fb); fprintf(stderr, "ftdude: %s: only 32-bit little-endian ELF is supported\n", path); return -1;
    }
    uint16_t mach = rd16(fb + 18);                 /* e_machine; AVR = 83 */
    if(mach != 83)
        fprintf(stderr, "ftdude: warning: %s: e_machine=%u (AVR is 83) - reading anyway\n", path, mach);

    uint32_t phoff = rd32(fb + 28);                /* e_phoff  */
    uint16_t phes  = rd16(fb + 42);                /* e_phentsize */
    uint16_t phnum = rd16(fb + 44);                /* e_phnum  */
    if(phes < 32) { free(fb); fprintf(stderr, "ftdude: %s: bad program-header size\n", path); return -1; }

    memset(img, 0xFF, cap);
    uint32_t len = 0;
    for(uint16_t k = 0; k < phnum; k++) {
        uint32_t po = phoff + (uint32_t)k * phes;
        if(po + 32 > (uint32_t)fsz) break;
        const uint8_t* ph = fb + po;
        if(rd32(ph + 0) != 1) continue;            /* nur PT_LOAD */
        uint32_t off  = rd32(ph + 4);              /* p_offset  */
        uint32_t addr = rd32(ph + 12);             /* p_paddr = Flash-LMA */
        uint32_t fs   = rd32(ph + 16);             /* p_filesz  */
        if(fs == 0) continue;
        if(off + fs > (uint32_t)fsz) continue;     /* defektes Segment ueberspringen */
        for(uint32_t i = 0; i < fs; i++) {
            uint32_t a = addr + i;
            if(a < cap) { img[a] = fb[off + i]; if(a + 1 > len) len = a + 1; }
        }
    }
    free(fb);
    return (long)len;
}
