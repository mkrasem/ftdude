/* Minimal-Stub fuer Syntax-Check (gcc -Icheck -fsyntax-only). Der echte Build
 * nimmt das FTDI-D2XX-SDK (Geschwister-Ordner ftd2xx/ bzw. /usr/local/include). */
#ifndef FTD2XX_H
#define FTD2XX_H
typedef void*          FT_HANDLE;
typedef unsigned long  FT_STATUS;
typedef unsigned long  DWORD;
typedef unsigned long  ULONG;
typedef unsigned char  UCHAR;
typedef unsigned char  uint8;
typedef unsigned short uint16;
#ifndef TRUE
#define TRUE  1
#define FALSE 0
#endif
#define FT_OK 0
#define FT_PURGE_RX 1
#define FT_PURGE_TX 2
#define FT_BITMODE_RESET        0x00
#define FT_BITMODE_MPSSE        0x02
#define FT_BITMODE_SYNC_BITBANG 0x04
/* Geraetetypen -- Werte identisch zum offiziellen FTDI-Enum (SDK ftd2xx.h). */
enum { FT_DEVICE_2232C = 4,  FT_DEVICE_232R = 5,  FT_DEVICE_2232H = 6,
       FT_DEVICE_4232H = 7,  FT_DEVICE_232H = 8,
       FT_DEVICE_4222H_0 = 10, FT_DEVICE_4222H_1_2 = 11, FT_DEVICE_4222H_3 = 12,
       FT_DEVICE_2233HP = 17, FT_DEVICE_4233HP = 18, FT_DEVICE_2232HP = 19,
       FT_DEVICE_4232HP = 20, FT_DEVICE_233HP = 21,  FT_DEVICE_232HP = 22,
       FT_DEVICE_2232HA = 23, FT_DEVICE_4232HA = 24 };
FT_STATUS FT_Open(int, FT_HANDLE*);
FT_STATUS FT_Close(FT_HANDLE);
FT_STATUS FT_Write(FT_HANDLE, void*, DWORD, DWORD*);
FT_STATUS FT_Read(FT_HANDLE, void*, DWORD, DWORD*);
FT_STATUS FT_SetBitMode(FT_HANDLE, UCHAR, UCHAR);
FT_STATUS FT_SetLatencyTimer(FT_HANDLE, UCHAR);
FT_STATUS FT_SetUSBParameters(FT_HANDLE, ULONG, ULONG);
FT_STATUS FT_SetTimeouts(FT_HANDLE, ULONG, ULONG);
FT_STATUS FT_SetBaudRate(FT_HANDLE, ULONG);
FT_STATUS FT_Purge(FT_HANDLE, ULONG);
FT_STATUS FT_CreateDeviceInfoList(DWORD*);
FT_STATUS FT_GetDeviceInfoDetail(DWORD, DWORD*, DWORD*, DWORD*, DWORD*, char*, char*, FT_HANDLE*);
#endif
