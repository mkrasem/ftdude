/* ftdi_compat.h - Fallback-Defines fuer aeltere D2XX-SDK-Header.
 *
 * NACH ftd2xx.h einbinden. Die Werte sind identisch zum offiziellen
 * FTDI-Enum (das Enum ist ABI; neue Typen werden nur angehaengt).
 * Auf aktuellen SDKs sind die Konstanten bereits als Enum vorhanden --
 * ein #define mit identischem Wert nach dem Include ist dann wirkungslos.
 * Hinweis: FT_DEVICE_232RN existiert (Stand SDK 2024) nicht; der FT232RN
 * meldet sich als FT_DEVICE_232R (Drop-in-Ersatz der R-Serie).
 */
#ifndef FTDUDE_FTDI_COMPAT_H
#define FTDUDE_FTDI_COMPAT_H

#ifndef FT_DEVICE_2232C
#define FT_DEVICE_2232C  4    /* FT2232C/D/L-Familie */
#endif
#ifndef FT_DEVICE_4232H
#define FT_DEVICE_4232H  7
#endif
#ifndef FT_DEVICE_2233HP
#define FT_DEVICE_2233HP 17
#endif
#ifndef FT_DEVICE_4233HP
#define FT_DEVICE_4233HP 18
#endif
#ifndef FT_DEVICE_2232HP
#define FT_DEVICE_2232HP 19
#endif
#ifndef FT_DEVICE_4232HP
#define FT_DEVICE_4232HP 20
#endif
#ifndef FT_DEVICE_233HP
#define FT_DEVICE_233HP  21
#endif
#ifndef FT_DEVICE_232HP
#define FT_DEVICE_232HP  22
#endif
#ifndef FT_DEVICE_2232HA
#define FT_DEVICE_2232HA 23
#endif
#ifndef FT_DEVICE_4232HA
#define FT_DEVICE_4232HA 24
#endif

/* CBUS-Bitbang-Modus (FT232R/FT-X; auf dem FT232H nur AC5/6/8/9) -- in
 * aelteren ftd2xx.h-Staenden nicht definiert. */
#ifndef FT_BITMODE_CBUS_BITBANG
#define FT_BITMODE_CBUS_BITBANG 0x20
#endif

/* 1 wenn der Typ ein MPSSE-High-Byte (ACBUS, Kommando 0x82) besitzt.
 * FT4232H/HA/HP haben je Kanal NUR das Low-Byte. */
#define FTDUDE_HAS_HIGH_BYTE(ty) ( \
    (ty) == FT_DEVICE_232H   || (ty) == FT_DEVICE_2232H  || \
    (ty) == FT_DEVICE_2232C  || \
    (ty) == FT_DEVICE_232HP  || (ty) == FT_DEVICE_233HP  || \
    (ty) == FT_DEVICE_2232HP || (ty) == FT_DEVICE_2233HP || \
    (ty) == FT_DEVICE_2232HA )

/* Breite des High-Bytes in Bit (FT2232C/D: nur AC0..AC3). */
#define FTDUDE_HIGH_BYTE_BITS(ty) ((ty) == FT_DEVICE_2232C ? 4 : 8)

/* 1 wenn der Typ eine MPSSE-Engine besitzt, die ftdude ansprechen kann. */
#define FTDUDE_IS_MPSSE_TYPE(ty) ( \
    (ty) == FT_DEVICE_2232H  || (ty) == FT_DEVICE_232H   || \
    (ty) == FT_DEVICE_4232H  || (ty) == FT_DEVICE_2232C  || \
    (ty) == FT_DEVICE_2233HP || (ty) == FT_DEVICE_4233HP || \
    (ty) == FT_DEVICE_2232HP || (ty) == FT_DEVICE_4232HP || \
    (ty) == FT_DEVICE_233HP  || (ty) == FT_DEVICE_232HP  || \
    (ty) == FT_DEVICE_2232HA || (ty) == FT_DEVICE_4232HA )

#endif
