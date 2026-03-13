/*
 * Copyright (C) 2026 AmigaBTStack Contributors
 * BSD-3-Clause — see LICENSE in project root
 *
 * hal_cpu_amigaos4.c
 *
 * CPU/IRQ HAL stubs for AmigaOS 4.
 * These are no-ops — the embedded HAL IRQ model doesn't apply to AmigaOS.
 * BTstack is single-threaded; concurrency is handled via Exec signals.
 */

#include "hal_cpu.h"

void hal_cpu_disable_irqs(void){
    /* no-op on AmigaOS 4 */
}

void hal_cpu_enable_irqs(void){
    /* no-op on AmigaOS 4 */
}

void hal_cpu_enable_irqs_and_sleep(void){
    /* no-op — the run loop handles sleeping via IExec->Wait() */
}
