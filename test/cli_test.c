/* cli_test.c -- Unit test for cli_parse_memspec (incl. Windows drive-letter paths).
 *
 * Build + run (from the ftdude root):
 *   gcc -std=c11 -Isrc test/cli_test.c src/common/cli.c -o cli_test && ./cli_test
 * (On Windows/MSVC analogously, or add it to CMake as its own test target.)
 *
 * Exit code 0 = all tests passed, 1 = at least one failure.
 */
#include "common/cli.h"
#include <stdio.h>
#include <string.h>

static int fails = 0;

static void expect(const char* spec, int want_rc, MemKind kind, MemOp op, char fmt, const char* file) {
    MemSpec m;
    int rc = cli_parse_memspec(spec, &m);   /* memsets m internally, even on error */
    int ok = (rc == want_rc);
    if(rc == 0 && want_rc == 0)
        ok = ok && m.kind == kind && m.op == op && (m.fmt ? m.fmt : 0) == fmt && !strcmp(m.file, file);
    if(ok) {
        printf("  [PASS] %s\n", spec);
    } else {
        fails++;
        printf("  [FAIL] %s  (rc=%d kind=%d op=%d fmt='%c' file='%s')\n",
               spec, rc, m.kind, m.op, m.fmt ? m.fmt : '0', rc == 0 ? m.file : "");
    }
}

int main(void) {
    printf("cli_parse_memspec unit tests\n");

    /* --- Windows drive-letter paths (drive-letter-safe parsing) --- */
    expect("flash:w:C:\\Users\\mkras\\fw.hex:i", 0, MEM_FLASH,  OP_WRITE,  'i', "C:\\Users\\mkras\\fw.hex");
    expect("flash:w:C:\\Users\\mkras\\fw.hex",   0, MEM_FLASH,  OP_WRITE,  0,   "C:\\Users\\mkras\\fw.hex");
    expect("flash:r:D:\\dump.bin:r",             0, MEM_FLASH,  OP_READ,   'r', "D:\\dump.bin");
    expect("eeprom:w:C:\\a:b\\ee.hex:i",         0, MEM_EEPROM, OP_WRITE,  'i', "C:\\a:b\\ee.hex");  /* several ':' */

    /* --- ordinary forms --- */
    expect("flash:w:blink.hex:i",                0, MEM_FLASH,  OP_WRITE,  'i', "blink.hex");
    expect("flash:r:dump.hex",                   0, MEM_FLASH,  OP_READ,   0,   "dump.hex");
    expect("flash:v:fw.hex:i",                   0, MEM_FLASH,  OP_VERIFY, 'i', "fw.hex");
    expect("flash:w:fw.bin:r",                   0, MEM_FLASH,  OP_WRITE,  'r', "fw.bin");
    expect("flash:v:fixtures\\blink328.hex:i",   0, MEM_FLASH,  OP_VERIFY, 'i', "fixtures\\blink328.hex");
    expect("eeprom:r:ee.hex:i",                  0, MEM_EEPROM, OP_READ,   'i', "ee.hex");
    expect("lfuse:r:-:h",                        0, MEM_LFUSE,  OP_READ,   'h', "-");
    expect("hfuse:w:0xC1:m",                     0, MEM_HFUSE,  OP_WRITE,  'm', "0xC1");
    expect("efuse:v:0xFD:m",                     0, MEM_EFUSE,  OP_VERIFY, 'm', "0xFD");
    expect("lock:r:-:h",                         0, MEM_LOCK,   OP_READ,   'h', "-");
    expect("signature:r:-:h",                    0, MEM_SIGNATURE, OP_READ, 'h', "-");
    expect("sig:r:-:h",                          0, MEM_SIGNATURE, OP_READ, 'h', "-");

    /* --- error cases --- */
    expect("bogus:r:-:h", -1, 0, 0, 0, "");   /* unknown memory type */
    expect("flash:x:f:i", -1, 0, 0, 0, "");   /* unknown op */
    expect("flash:w",     -1, 0, 0, 0, "");   /* no file */
    expect("flash",       -1, 0, 0, 0, "");   /* memtype only */

    if(fails)
        printf("\n%d FAIL\n", fails);
    else
        printf("\nALL PASS\n");
    return fails ? 1 : 0;
}
