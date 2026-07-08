#include "cli.h"
#include <string.h>
#include <stdio.h>

/* "flash:w:datei.hex:i" / "hfuse:r:-:h" / "flash:w:C:\pfad\fw.hex:i" -> MemSpec.
 * Memtyp und Op werden von links an den ersten zwei ':' getrennt. Der Rest ist
 * datei[:fmt]; das Format wird NUR abgetrennt, wenn das letzte ':'-Segment genau
 * EIN gueltiger Format-Buchstabe ist. Damit bleiben Windows-Laufwerkspfade (C:\..)
 * unversehrt. 0=ok, -1=Fehler. */
int cli_parse_memspec(const char* s, MemSpec* out) {
    char buf[600];
    memset(out, 0, sizeof(*out));
    if(strlen(s) >= sizeof(buf)) return -1;
    strcpy(buf, s);

    /* memtype (bis zum ersten ':') */
    char* c1 = strchr(buf, ':');
    if(!c1) return -1;
    *c1 = 0;
    const char* mt = buf;
    if(!strcmp(mt, "flash"))       out->kind = MEM_FLASH;
    else if(!strcmp(mt, "eeprom")) out->kind = MEM_EEPROM;
    else if(!strcmp(mt, "lfuse"))  out->kind = MEM_LFUSE;
    else if(!strcmp(mt, "hfuse"))  out->kind = MEM_HFUSE;
    else if(!strcmp(mt, "efuse"))  out->kind = MEM_EFUSE;
    else if(!strcmp(mt, "lock"))   out->kind = MEM_LOCK;
    else if(!strcmp(mt, "signature") || !strcmp(mt, "sig")) out->kind = MEM_SIGNATURE;
    else { fprintf(stderr, "ftdude: memory '%s' not supported (use flash|eeprom|lfuse|hfuse|efuse|lock|signature)\n", mt); return -1; }

    /* op (zwischen erstem und zweitem ':') */
    char* op = c1 + 1;
    char* c2 = strchr(op, ':');
    if(!c2) return -1;
    *c2 = 0;
    if(!strcmp(op, "w")) out->op = OP_WRITE;
    else if(!strcmp(op, "r")) out->op = OP_READ;
    else if(!strcmp(op, "v")) out->op = OP_VERIFY;
    else { fprintf(stderr, "ftdude: unknown op '%s'\n", op); return -1; }

    /* Rest = datei[:fmt]; Format nur abschneiden, wenn letztes Segment ein einzelner
     * Format-Buchstabe ist (a/i/r/s/e/h/d/b/o/m) -> C:\.. bleibt heil. */
    char* rest = c2 + 1;
    if(!*rest) return -1;                        /* leere Datei */
    char* lastc = strrchr(rest, ':');
    if(lastc && lastc[1] && !lastc[2] && strchr("aeirshdbom", lastc[1])) {
        out->fmt = lastc[1];
        *lastc = 0;
    } else {
        out->fmt = 0;
    }
    if(!*rest) return -1;                        /* Datei war nur ":x" o.ae. */
    snprintf(out->file, sizeof(out->file), "%s", rest);
    return 0;
}
