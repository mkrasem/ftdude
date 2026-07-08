/* json.h  -  Minimaler JSON-Ausgabehelfer fuer den --json-Modus (NDJSON auf stdout). */
#ifndef FTDUDE_JSON_H
#define FTDUDE_JSON_H
#include <stdio.h>
/* Zeichenkette JSON-escaped und in Anfuehrungszeichen ausgeben. */
void json_str(FILE* f, const char* s);
#endif
