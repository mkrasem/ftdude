/* Dummy-D2XX/FT4222 fuer einen lokalen LINK-Smoke-Test (alles No-Op/Fehler-frei).
 * NICHT Teil des echten Builds — der linkt die Vendor-Libs.
 * Nutzung: mit -Isrc -Icheck zusammen mit den src-Dateien linken. */
#include "ftd2xx.h"
#include "libft4222.h"
FT_STATUS FT_Open(int i, FT_HANDLE* h){ (void)i; *h=(FT_HANDLE)1; return FT_OK; }
FT_STATUS FT_Close(FT_HANDLE h){ (void)h; return FT_OK; }
FT_STATUS FT_Write(FT_HANDLE h, void* b, DWORD n, DWORD* w){ (void)h;(void)b; *w=n; return FT_OK; }
FT_STATUS FT_Read(FT_HANDLE h, void* b, DWORD n, DWORD* r){ (void)h; for(DWORD k=0;k<n;k++)((unsigned char*)b)[k]=0xFF; *r=n; return FT_OK; }
FT_STATUS FT_SetBitMode(FT_HANDLE h, UCHAR a, UCHAR b){ (void)h;(void)a;(void)b; return FT_OK; }
FT_STATUS FT_SetLatencyTimer(FT_HANDLE h, UCHAR a){ (void)h;(void)a; return FT_OK; }
FT_STATUS FT_SetUSBParameters(FT_HANDLE h, ULONG a, ULONG b){ (void)h;(void)a;(void)b; return FT_OK; }
FT_STATUS FT_SetTimeouts(FT_HANDLE h, ULONG a, ULONG b){ (void)h;(void)a;(void)b; return FT_OK; }
FT_STATUS FT_SetBaudRate(FT_HANDLE h, ULONG a){ (void)h;(void)a; return FT_OK; }
FT_STATUS FT_Purge(FT_HANDLE h, ULONG a){ (void)h;(void)a; return FT_OK; }
FT_STATUS FT_CreateDeviceInfoList(DWORD* n){ *n=1; return FT_OK; }
FT_STATUS FT_GetDeviceInfoDetail(DWORD i, DWORD* fl, DWORD* ty, DWORD* id, DWORD* lo, char* ser, char* desc, FT_HANDLE* h){
    (void)i;(void)fl;(void)id;(void)lo; *ty=FT_DEVICE_232H; ser[0]=0; desc[0]='X'; desc[1]=0; *h=0; return FT_OK; }
FT4222_STATUS FT4222_SetClock(FT_HANDLE h, FT4222_ClockRate r){ (void)h;(void)r; return FT4222_OK; }
FT4222_STATUS FT4222_SPIMaster_Init(FT_HANDLE h, FT4222_SPIMode a, FT4222_SPIClock b, FT4222_SPICPOL c, FT4222_SPICPHA d, uint8 e){ (void)h;(void)a;(void)b;(void)c;(void)d;(void)e; return FT4222_OK; }
FT4222_STATUS FT4222_SPIMaster_SingleReadWrite(FT_HANDLE h, uint8* rx, uint8* tx, uint16 n, uint16* got, int end){ (void)h;(void)tx;(void)end; for(uint16 k=0;k<n;k++)rx[k]=0xFF; *got=n; return FT4222_OK; }
FT4222_STATUS FT4222_GPIO_Init(FT_HANDLE h, GPIO_Dir d[4]){ (void)h;(void)d; return FT4222_OK; }
FT4222_STATUS FT4222_GPIO_Write(FT_HANDLE h, GPIO_Port p, int v){ (void)h;(void)p;(void)v; return FT4222_OK; }
FT4222_STATUS FT4222_GPIO_Read(FT_HANDLE h, GPIO_Port p, int* v){ (void)h;(void)p; *v=0; return FT4222_OK; }
FT4222_STATUS FT4222_SetSuspendOut(FT_HANDLE h, int v){ (void)h;(void)v; return FT4222_OK; }
FT4222_STATUS FT4222_SetWakeUpInterrupt(FT_HANDLE h, int v){ (void)h;(void)v; return FT4222_OK; }
FT4222_STATUS FT4222_UnInitialize(FT_HANDLE h){ (void)h; return FT4222_OK; }
