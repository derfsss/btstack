/*
 * Copyright (C) 2026 AmigaBTStack Contributors
 * BSD-3-Clause — see LICENSE in project root
 *
 * btstack_run_loop_amigaos4.h
 *
 * BTstack run loop implementation for AmigaOS 4.
 * Uses Exec signals + timer.device instead of POSIX select().
 */

#ifndef BTSTACK_RUN_LOOP_AMIGAOS4_H
#define BTSTACK_RUN_LOOP_AMIGAOS4_H

#include "btstack_run_loop.h"

#if defined __cplusplus
extern "C" {
#endif

/**
 * @brief Provide btstack_run_loop_amigaos4 instance
 */
const btstack_run_loop_t * btstack_run_loop_amigaos4_get_instance(void);

/**
 * @brief Set an additional signal mask to include in the Wait() call.
 * @param signal_mask   extra signal bits to wait on (e.g. USBFD rx signal)
 *
 * Call this before btstack_run_loop_execute() to include external signals
 * in the main loop's Wait() mask. When any of these signals arrive,
 * data sources with DATA_SOURCE_CALLBACK_POLL will be polled.
 */
void btstack_run_loop_amigaos4_set_external_signals(uint32_t signal_mask);

#if defined __cplusplus
}
#endif

#endif /* BTSTACK_RUN_LOOP_AMIGAOS4_H */
