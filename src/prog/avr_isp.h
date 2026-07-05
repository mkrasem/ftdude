#pragma once
#include "prog.h"
#include "spi.h"
/* AVR-ISP-Programmer, der ueber einen SPI-Transport arbeitet.
 * Fuellt *pg und haengt xport als Kontext an. */
void avr_isp_bind(Programmer* pg, SpiXport* xport);
