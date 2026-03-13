/*
 * hal_led_amigaos4.c — LED HAL stub (no-op on AmigaOS)
 *
 * BTstack examples call hal_led_toggle(). Provide a stub.
 */

#include "hal_led.h"

void hal_led_toggle(void){
    /* no hardware LEDs to toggle on Amiga */
}
