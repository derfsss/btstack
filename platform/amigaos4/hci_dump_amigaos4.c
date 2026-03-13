/*
 * Copyright (C) 2026 AmigaBTStack Contributors
 * BSD-3-Clause — see LICENSE in project root
 *
 * hci_dump_amigaos4.c
 *
 * HCI packet logging to file on AmigaOS 4.
 * Uses standard C stdio (fopen/fwrite) via newlib.
 * Supports PacketLogger, BlueZ hcidump, and BT Snoop formats.
 */

#define BTSTACK_FILE__ "hci_dump_amigaos4.c"

#include "btstack_config.h"
#include "hci_dump_amigaos4.h"
#include "btstack_debug.h"
#include "btstack_util.h"
#include "hci_dump.h"

#include <stdio.h>
#include <string.h>
#include <proto/timer.h>
#include <devices/timer.h>

static FILE *dump_file;
static int   dump_format;
static char  log_message_buffer[HCI_DUMP_MAX_MESSAGE_LEN];

/* Forward declaration — we use the ITimer from the run loop.
 * For the dump, we use a simpler approach: read system time via
 * the timer.device interface cached globally. If not available,
 * timestamps are zero. */
extern struct TimerIFace *ITimerLocal;

static void get_time(uint32_t *tv_sec, uint32_t *tv_us){
    *tv_sec = 0;
    *tv_us  = 0;
    if (ITimerLocal){
        struct TimeVal tv;
        ITimerLocal->GetSysTime(&tv);
        *tv_sec = (uint32_t)tv.Seconds;
        *tv_us  = (uint32_t)tv.Microseconds;
    }
}

static void hci_dump_amigaos4_reset(void){
    if (!dump_file) return;
    /* Truncate by reopening */
    /* Not critical — just lose old data */
}

static void hci_dump_amigaos4_log_packet(uint8_t packet_type, uint8_t in,
                                           uint8_t *packet, uint16_t len){
    if (!dump_file) return;

    static union {
        uint8_t header_bluez[HCI_DUMP_HEADER_SIZE_BLUEZ];
        uint8_t header_packetlogger[HCI_DUMP_HEADER_SIZE_PACKETLOGGER];
        uint8_t header_btsnoop[HCI_DUMP_HEADER_SIZE_BTSNOOP + 1];
    } header;

    uint32_t tv_sec, tv_us;
    get_time(&tv_sec, &tv_us);

    uint16_t header_len = 0;
    switch (dump_format){
        case HCI_DUMP_BLUEZ:
            hci_dump_setup_header_bluez(header.header_bluez,
                                         tv_sec, tv_us, packet_type, in, len);
            header_len = HCI_DUMP_HEADER_SIZE_BLUEZ;
            break;
        case HCI_DUMP_PACKETLOGGER:
            hci_dump_setup_header_packetlogger(header.header_packetlogger,
                                                tv_sec, tv_us, packet_type, in, len);
            header_len = HCI_DUMP_HEADER_SIZE_PACKETLOGGER;
            break;
        case HCI_DUMP_BTSNOOP: {
            uint64_t ts_usec = 0xdcddb30f2f8000ULL +
                               1000000ULL * tv_sec + tv_us;
            hci_dump_setup_header_btsnoop(header.header_btsnoop,
                                           (uint32_t)(ts_usec >> 32),
                                           (uint32_t)(ts_usec & 0xFFFFFFFF),
                                           0, packet_type, in, len + 1);
            header.header_btsnoop[HCI_DUMP_HEADER_SIZE_BTSNOOP] = packet_type;
            header_len = HCI_DUMP_HEADER_SIZE_BTSNOOP + 1;
            break;
        }
        default:
            return;
    }

    fwrite(&header, 1, header_len, dump_file);
    fwrite(packet, 1, len, dump_file);
    fflush(dump_file);
}

static void hci_dump_amigaos4_log_message(int log_level, const char *format,
                                            va_list argptr){
    (void)log_level;
    if (!dump_file) return;
    int msg_len = vsnprintf(log_message_buffer, sizeof(log_message_buffer),
                            format, argptr);
    if (msg_len < 0) return;
    uint16_t len = (uint16_t)btstack_min((int)sizeof(log_message_buffer), msg_len);
    hci_dump_amigaos4_log_packet(LOG_MESSAGE_PACKET, 0,
                                  (uint8_t *)log_message_buffer, len);
}

/* ── Public API ── */

int hci_dump_amigaos4_open(const char *filename, hci_dump_format_t format){
    dump_format = format;
    dump_file = fopen(filename, "wb");
    if (!dump_file){
        printf("hci_dump: failed to open %s\n", filename);
        return -1;
    }

    if (format == HCI_DUMP_BTSNOOP){
        static const uint8_t file_header[] = {
            0x62, 0x74, 0x73, 0x6E, 0x6F, 0x6F, 0x70, 0x00,
            0x00, 0x00, 0x00, 0x01,
            0x00, 0x00, 0x03, 0xEA,
        };
        fwrite(file_header, 1, sizeof(file_header), dump_file);
        fflush(dump_file);
    }
    return 0;
}

void hci_dump_amigaos4_close(void){
    if (dump_file){
        fclose(dump_file);
        dump_file = NULL;
    }
}

const hci_dump_t * hci_dump_amigaos4_get_instance(void){
    static const hci_dump_t instance = {
        &hci_dump_amigaos4_reset,
        &hci_dump_amigaos4_log_packet,
        &hci_dump_amigaos4_log_message,
    };
    return &instance;
}
