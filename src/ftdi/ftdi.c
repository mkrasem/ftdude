#include "ftdi/ftdi.h"
#include "ftd2xx.h"
#include "ftdi/ftdi_compat.h"
#include <string.h>
#include <stdio.h>

int ftdi_list(FtdiDev* out, int max) {
    DWORD n = 0, i, fl, ty, id, lo; char ser[64], desc[128]; FT_HANDLE hh; int c = 0;
    if(FT_CreateDeviceInfoList(&n) != FT_OK) return -1;
    for(i = 0; i < n && c < max; i++) {
        if(FT_GetDeviceInfoDetail(i, &fl, &ty, &id, &lo, ser, desc, &hh) != FT_OK) continue;
        size_t L = strlen(desc);
        if(L >= 2 && desc[L-2] == ' ' && desc[L-1] >= 'B' && desc[L-1] <= 'D') continue;  /* Kanal B..D (A ist der Programmier-Kanal) */
        out[c].index = (int)i; out[c].type = ty;
        snprintf(out[c].serial, sizeof(out[c].serial), "%s", ser);
        snprintf(out[c].desc, sizeof(out[c].desc), "%s", desc);
        c++;
    }
    return c;
}
const char* ftdi_type_name(unsigned long ty) {
    switch(ty) {
        case FT_DEVICE_232R:   return "FT232R";     /* auch FT232RN/FT245R(N): kein eigener Typcode */
        case FT_DEVICE_2232H:  return "FT2232H";
        case FT_DEVICE_232H:   return "FT232H";
        case FT_DEVICE_4232H:  return "FT4232H";    /* inkl. FT4232HA */
        case FT_DEVICE_2232C:  return "FT2232D";    /* C/D/L-Familie meldet Typ 4 */
        case FT_DEVICE_2233HP: return "FT2233HP";
        case FT_DEVICE_4233HP: return "FT4233HP";
        case FT_DEVICE_2232HP: return "FT2232HP";
        case FT_DEVICE_4232HP: return "FT4232HP";
        case FT_DEVICE_233HP:  return "FT233HP";
        case FT_DEVICE_232HP:  return "FT232HP";
        case FT_DEVICE_2232HA: return "FT2232HA";
        case FT_DEVICE_4232HA: return "FT4232HA";
        case FT_DEVICE_4222H_0: case FT_DEVICE_4222H_1_2: case FT_DEVICE_4222H_3: return "FT4222";
        default: return "FTDI";
    }
}
const char* ftdi_default_prog(unsigned long ty) {
    switch(ty) {
        case FT_DEVICE_232R:   return "bitbang";   /* FT232R/RN, FT245R/RN (Sync-Bitbang D0..D3) */
        case FT_DEVICE_2232H:
        case FT_DEVICE_232H:
        case FT_DEVICE_4232H:                      /* MPSSE auf Kanal A (und B via -P) */
        case FT_DEVICE_2232C:                      /* FT2232D: MPSSE mit 12-MHz-Basis */
        case FT_DEVICE_2233HP: case FT_DEVICE_4233HP:
        case FT_DEVICE_2232HP: case FT_DEVICE_4232HP:
        case FT_DEVICE_233HP:  case FT_DEVICE_232HP:
        case FT_DEVICE_2232HA: case FT_DEVICE_4232HA:
                               return "mpsse";
        case FT_DEVICE_4222H_0: case FT_DEVICE_4222H_1_2: case FT_DEVICE_4222H_3: return "ft4222";
        default: return 0;
    }
}
