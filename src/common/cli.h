#pragma once
typedef enum { OP_NONE, OP_WRITE, OP_READ, OP_VERIFY } MemOp;
typedef enum { MEM_FLASH, MEM_EEPROM, MEM_LFUSE, MEM_HFUSE, MEM_EFUSE, MEM_LOCK, MEM_SIGNATURE } MemKind;
/* fmt = optionales Ausgabeformat aus dem -U-String (i/h/d/b/o/m); 0 wenn keins. */
typedef struct { MemOp op; MemKind kind; char fmt; char file[512]; } MemSpec;
/* "flash:w:datei.hex:i" / "hfuse:r:-:h" -> MemSpec. 0=ok, -1=Fehler. */
int cli_parse_memspec(const char* s, MemSpec* out);
