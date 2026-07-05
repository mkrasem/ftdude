#include "ftdi/ftdi.h"
#include "ftd2xx.h"
#include <string.h>
#include <stdio.h>

int ftdi_list(FtdiDev* out, int max) {
    DWORD n = 0, i, fl, ty, id, lo; char ser[64], desc[128]; FT_HANDLE hh; int c = 0;
    if(FT_CreateDeviceInfoList(&n) != FT_OK) return -1;
    for(i = 0; i < n && c < max; i++) {
        if(FT_GetDeviceInfoDetail(i, &fl, &ty, &id, &lo, ser, desc, &hh) != FT_OK) continue;
        size_t L = strlen(desc);
        if(L >= 2 && desc[L-1] == 'B' && desc[L-2] == ' ') continue;   /* 2. Kanal (A ist die nutzbare) */
        out[c].index = (int)i; out[c].type = ty;
        snprintf(out[c].serial, sizeof(out[c].serial), "%s", ser);
        snprintf(out[c].desc, sizeof(out[c].desc), "%s", desc);
        c++;
    }
    return c;
}
const char* ftdi_type_name(unsigned long ty) {
    switch(ty) {
        case FT_DEVICE_232R:  return "FT232R";
        case FT_DEVICE_2232H: return "FT2232H";
        case FT_DEVICE_232H:  return "FT232H";
        case FT_DEVICE_4222H_0: case FT_DEVICE_4222H_1_2: case FT_DEVICE_4222H_3: return "FT4222";
        default: return "FTDI";
    }
}
const char* ftdi_default_prog(unsigned long ty) {
    switch(ty) {
        case FT_DEVICE_232R:  return "bitbang";
        case FT_DEVICE_2232H:
        case FT_DEVICE_232H:  return "mpsse";
        case FT_DEVICE_4222H_0: case FT_DEVICE_4222H_1_2: case FT_DEVICE_4222H_3: return "ft4222";
        default: return 0;
    }
}
