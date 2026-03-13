/*
 * Copyright (C) 2026 AmigaBTStack Contributors
 * BSD-3-Clause — see LICENSE in project root
 *
 * hal_time_ms_amigaos4.c
 *
 * Millisecond clock for BTstack's embedded HAL.
 * Uses the same ITimer/ReadEClock as the run loop.
 */

#include "hal_time_ms.h"
#include "btstack_run_loop.h"

uint32_t hal_time_ms(void){
    return btstack_run_loop_get_time_ms();
}
