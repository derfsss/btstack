/*
 * Copyright (C) 2026 AmigaBTStack Contributors
 * BSD-3-Clause — see LICENSE in project root
 *
 * btstack_run_loop_amigaos4.c
 *
 * BTstack run loop for AmigaOS 4.
 *
 * Instead of POSIX select() on file descriptors, this uses:
 *   - Exec signals for event notification (IExec->Wait())
 *   - timer.device for timeouts and get_time_ms()
 *   - DATA_SOURCE_CALLBACK_POLL for data sources (no fd support)
 */

#define BTSTACK_FILE__ "btstack_run_loop_amigaos4.c"

#include "btstack_run_loop_amigaos4.h"
#include "btstack_run_loop.h"
#include "btstack_linked_list.h"
#include "btstack_util.h"
#include "btstack_debug.h"

#include <proto/exec.h>
#include <proto/timer.h>
#include <devices/timer.h>
#include <exec/io.h>

#include <string.h>
#include <stdio.h>

/* ── Timer device state ── */

static struct MsgPort  *timer_port;
static struct TimeRequest *timer_req;
struct TimerIFace *ITimerLocal;              /* shared with hci_dump_amigaos4.c */
static ULONG  timer_signal;                 /* 1 << timer_port->mp_SigBit */

static struct EClockVal eclock_base;
static uint32_t eclock_freq;                /* ticks per second */

/* ── Run loop state ── */

static bool     exit_requested;
static uint32_t external_signals;           /* extra signals to wait on */

/* Signal bit for execute_on_main_thread() */
static int8_t   callback_sig_bit = -1;
static uint32_t callback_signal;
static struct Task *main_task;

/* Pending timer request active flag */
static bool timer_request_pending;

/* ── Time ── */

static uint32_t btstack_run_loop_amigaos4_get_time_ms(void){
    struct EClockVal now;
    ITimerLocal->ReadEClock(&now);

    /* Compute elapsed ticks since base (64-bit math) */
    uint64_t base = ((uint64_t)eclock_base.ev_hi << 32) | eclock_base.ev_lo;
    uint64_t curr = ((uint64_t)now.ev_hi << 32) | now.ev_lo;
    uint64_t elapsed = curr - base;

    /* Convert to milliseconds */
    return (uint32_t)(elapsed * 1000 / eclock_freq);
}

/* ── Timer device helpers ── */

static void cancel_timer_request(void){
    if (!timer_request_pending) return;
    IExec->AbortIO((struct IORequest *)timer_req);
    IExec->WaitIO((struct IORequest *)timer_req);
    /* Drain the message from the port */
    while (IExec->GetMsg(timer_port)) {}
    timer_request_pending = false;
}

static void schedule_timer_at_ms(uint32_t target_ms){
    cancel_timer_request();

    uint32_t now_ms = btstack_run_loop_amigaos4_get_time_ms();
    int32_t delta = (int32_t)(target_ms - now_ms);
    if (delta < 1) delta = 1;

    timer_req->Request.io_Command = TR_ADDREQUEST;
    timer_req->Time.Seconds  = delta / 1000;
    timer_req->Time.Microseconds = (delta % 1000) * 1000;
    IExec->SendIO((struct IORequest *)timer_req);
    timer_request_pending = true;
}

/* ── Data source management ── */

static void btstack_run_loop_amigaos4_add_data_source(btstack_data_source_t *ds){
    btstack_run_loop_base_add_data_source(ds);
}

static bool btstack_run_loop_amigaos4_remove_data_source(btstack_data_source_t *ds){
    return btstack_run_loop_base_remove_data_source(ds);
}

/* ── Timer management ── */

static void btstack_run_loop_amigaos4_set_timer(btstack_timer_source_t *ts, uint32_t timeout_in_ms){
    uint32_t now = btstack_run_loop_amigaos4_get_time_ms();
    ts->timeout = now + timeout_in_ms;
}

static void btstack_run_loop_amigaos4_add_timer(btstack_timer_source_t *ts){
    btstack_run_loop_base_add_timer(ts);
}

static bool btstack_run_loop_amigaos4_remove_timer(btstack_timer_source_t *ts){
    return btstack_run_loop_base_remove_timer(ts);
}

/* ── Main loop ── */

static void btstack_run_loop_amigaos4_execute(void){
    exit_requested = false;

    while (!exit_requested){
        /* Build wait mask: timer + callbacks + external (HCI rx etc.) */
        uint32_t wait_mask = callback_signal | external_signals;

        /* Schedule timer.device for nearest BTstack timer */
        uint32_t now_ms = btstack_run_loop_amigaos4_get_time_ms();
        int32_t delta_ms = btstack_run_loop_base_get_time_until_timeout(now_ms);
        if (delta_ms >= 0){
            schedule_timer_at_ms(now_ms + (uint32_t)delta_ms);
            wait_mask |= timer_signal;
        }

        /* Wait for any event */
        uint32_t signals = IExec->Wait(wait_mask);

        /* Timer fired */
        if (signals & timer_signal){
            /* Collect the reply */
            IExec->WaitIO((struct IORequest *)timer_req);
            while (IExec->GetMsg(timer_port)) {}
            timer_request_pending = false;

            now_ms = btstack_run_loop_amigaos4_get_time_ms();
            btstack_run_loop_base_process_timers(now_ms);
        }

        /* External signals (e.g. HCI rx from USBFD) → poll data sources */
        if (signals & external_signals){
            btstack_run_loop_base_poll_data_sources();
        }

        /* Callback signal (execute_on_main_thread) */
        if (signals & callback_signal){
            btstack_run_loop_base_execute_callbacks();
        }
    }
}

static void btstack_run_loop_amigaos4_trigger_exit(void){
    exit_requested = true;
    /* Wake the main loop if it's waiting */
    if (main_task){
        IExec->Signal(main_task, callback_signal);
    }
}

/* ── Execute on main thread ── */

static void btstack_run_loop_amigaos4_execute_on_main_thread(
        btstack_context_callback_registration_t *callback_registration){
    btstack_run_loop_base_add_callback(callback_registration);
    if (main_task){
        IExec->Signal(main_task, callback_signal);
    }
}

/* ── Poll data sources from IRQ / other task ── */

static void btstack_run_loop_amigaos4_poll_data_sources_from_irq(void){
    if (main_task){
        IExec->Signal(main_task, callback_signal);
    }
}

/* ── Init / Deinit ── */

static void btstack_run_loop_amigaos4_init(void){
    btstack_run_loop_base_init();

    main_task = IExec->FindTask(NULL);

    /* Allocate signal for callbacks */
    callback_sig_bit = IExec->AllocSignal(-1);
    if (callback_sig_bit >= 0){
        callback_signal = 1UL << callback_sig_bit;
    } else {
        log_error("AllocSignal failed for callback");
        callback_signal = 0;
    }

    /* Open timer.device */
    timer_port = IExec->AllocSysObjectTags(ASOT_PORT, TAG_END);
    if (timer_port){
        timer_signal = 1UL << timer_port->mp_SigBit;
        timer_req = (struct TimeRequest *)IExec->AllocSysObjectTags(ASOT_IOREQUEST,
            ASOIOR_Size,    sizeof(struct TimeRequest),
            ASOIOR_ReplyPort, timer_port,
            TAG_END);
        if (timer_req){
            if (IExec->OpenDevice("timer.device", UNIT_MICROHZ,
                    (struct IORequest *)timer_req, 0) == 0){
                /* Get ITimer interface for ReadEClock */
                ITimerLocal = (struct TimerIFace *)IExec->GetInterface(
                    (struct Library *)timer_req->Request.io_Device, "main", 1, NULL);
                if (ITimerLocal){
                    eclock_freq = ITimerLocal->ReadEClock(&eclock_base);
                    log_info("timer.device opened, eclock_freq=%u", eclock_freq);
                } else {
                    log_error("GetInterface on timer.device failed");
                }
            } else {
                log_error("OpenDevice timer.device failed");
            }
        }
    }

    timer_request_pending = false;
    external_signals = 0;
    exit_requested = false;
}

/* ── Public API ── */

void btstack_run_loop_amigaos4_set_external_signals(uint32_t signal_mask){
    external_signals = signal_mask;
}

/* ── Run loop vtable ── */

static const btstack_run_loop_t btstack_run_loop_amigaos4 = {
    &btstack_run_loop_amigaos4_init,
    &btstack_run_loop_amigaos4_add_data_source,
    &btstack_run_loop_amigaos4_remove_data_source,
    &btstack_run_loop_base_enable_data_source_callbacks,
    &btstack_run_loop_base_disable_data_source_callbacks,
    &btstack_run_loop_amigaos4_set_timer,
    &btstack_run_loop_amigaos4_add_timer,
    &btstack_run_loop_amigaos4_remove_timer,
    &btstack_run_loop_amigaos4_execute,
    &btstack_run_loop_base_dump_timer,
    &btstack_run_loop_amigaos4_get_time_ms,
    &btstack_run_loop_amigaos4_poll_data_sources_from_irq,
    &btstack_run_loop_amigaos4_execute_on_main_thread,
    &btstack_run_loop_amigaos4_trigger_exit,
};

const btstack_run_loop_t * btstack_run_loop_amigaos4_get_instance(void){
    return &btstack_run_loop_amigaos4;
}
