#pragma once
#if !defined(_WIN32) && !defined(_POSIX_C_SOURCE)
#define _POSIX_C_SOURCE 199309L
#endif
#ifdef _WIN32
#include <windows.h>
static inline void msleep(int ms){ Sleep(ms); }
#else
#include <time.h>
static inline void msleep(int ms){ struct timespec t={ms/1000,(long)(ms%1000)*1000000L}; nanosleep(&t,0); }
#endif
