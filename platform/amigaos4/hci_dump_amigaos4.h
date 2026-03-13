/*
 * Copyright (C) 2026 AmigaBTStack Contributors
 * BSD-3-Clause — see LICENSE in project root
 *
 * hci_dump_amigaos4.h
 *
 * HCI packet logging to file on AmigaOS 4.
 * Supports PacketLogger, BlueZ hcidump, and BT Snoop formats.
 */

#ifndef HCI_DUMP_AMIGAOS4_H
#define HCI_DUMP_AMIGAOS4_H

#include <stdint.h>
#include <stdarg.h>
#include "hci_dump.h"

#if defined __cplusplus
extern "C" {
#endif

/**
 * @brief Get HCI Dump AmigaOS 4 instance
 */
const hci_dump_t * hci_dump_amigaos4_get_instance(void);

/**
 * @brief Open log file
 * @param filename  path, e.g. "T:hci_dump.pklg"
 * @param format    HCI_DUMP_PACKETLOGGER, HCI_DUMP_BLUEZ, or HCI_DUMP_BTSNOOP
 * @return 0 on success
 */
int hci_dump_amigaos4_open(const char *filename, hci_dump_format_t format);

/**
 * @brief Close log file
 */
void hci_dump_amigaos4_close(void);

#if defined __cplusplus
}
#endif

#endif /* HCI_DUMP_AMIGAOS4_H */
