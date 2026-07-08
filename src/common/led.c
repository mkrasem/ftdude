/* led.c  -  Zustand der optionalen Status-LED. Siehe led.h. */
#include "common/led.h"

static unsigned char g_mask = 0;   /* Pin-Maske; 0 = deaktiviert */
static int           g_on   = 0;   /* aktueller LED-Zustand       */

void led_config(int adbus_pin) {
    if(adbus_pin >= 4 && adbus_pin <= 7) g_mask = (unsigned char)(1u << adbus_pin);
    else                                 g_mask = 0;
    g_on = 0;
}

int led_enabled(void) { return g_mask != 0; }

unsigned char led_dir_mask(void) { return g_mask; }

unsigned char led_val_mask(void) { return (g_mask && g_on) ? g_mask : 0; }

void led_set(int on)  { g_on = on ? 1 : 0; }
void led_toggle(void) { g_on = !g_on; }
