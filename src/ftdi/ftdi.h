#pragma once
/* FTDI-Enumeration fuer Autodetect. Zaehlt nutzbare Interfaces
 * (2. Kanal eines FT2232H/FT4222 wird uebersprungen). */
typedef struct { int index; unsigned long type; char serial[64]; char desc[128]; } FtdiDev;

int         ftdi_list(FtdiDev* out, int max);       /* Anzahl, -1 = Fehler */
const char* ftdi_type_name(unsigned long type);
const char* ftdi_default_prog(unsigned long type);  /* passendes -c, NULL wenn unbekannt */

/* --led-Konfiguration gegen das MPSSE-Geraet an Index idx pruefen
 * (High-Byte-Faehigkeit, AC-Breite). 0 = ok, -1 = Fehler (Meldung auf stderr). */
int ftdi_led_check_mpsse(int idx);
