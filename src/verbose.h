#pragma once
#include <stdio.h>
/* Globale Ausgabe-/Ablauf-Schalter. */
extern int ftdude_verbose;   /* 0=aus; 1 (-v): Protokoll-Debug; 2 (-vv): + roher Transport-Byte-Trace */
extern int ftdude_dryrun;    /* -n: nichts wirklich schreiben */
extern int ftdude_quiet;     /* -q: Status/Fortschritt unterdruecken (Fehler bleiben) */
extern int ftdude_json;      /* --json: maschinenlesbare NDJSON-Ergebnisse auf stdout */

/* -vv: einen rohen Transport-Transfer hexdumpen. dir: '>' = TX, '<' = RX.
 * Lange Transfers werden auf 32 Bytes gekuerzt (Rest als Zaehler). */
static inline void ftdude_trace(const char* tag, char dir, const void* buf, int n) {
    const unsigned char* b = (const unsigned char*)buf;
    int show = n > 32 ? 32 : n, i;
    if(ftdude_verbose < 2 || n <= 0) return;
    fprintf(stderr, "[%s %c%c]", tag, dir, dir);
    for(i = 0; i < show; i++) fprintf(stderr, " %02x", b[i]);
    if(show < n) fprintf(stderr, " ... (+%d)", n - show);
    fprintf(stderr, "\n");
}
