/*
 * Copyright (C) 2026 AmigaBTStack Contributors
 * BSD-3-Clause — see LICENSE in project root
 *
 * btstack_tlv_amigaos4.h
 *
 * BTstack TLV persistent storage for AmigaOS 4.
 * Uses standard C stdio (via newlib) for file I/O.
 * Same append-log format as the POSIX TLV implementation.
 */

#ifndef BTSTACK_TLV_AMIGAOS4_H
#define BTSTACK_TLV_AMIGAOS4_H

#include <stdint.h>
#include <stdio.h>
#include "btstack_tlv.h"
#include "btstack_linked_list.h"

#if defined __cplusplus
extern "C" {
#endif

typedef struct {
    btstack_linked_list_t entry_list;
    const char *db_path;
    FILE *file;
} btstack_tlv_amigaos4_t;

/**
 * @brief Init Tag Length Value Store
 * @param context   btstack_tlv_amigaos4_t
 * @param db_path   file path, e.g. "ENVARC:Bluetooth/btstack_AA-BB-CC.tlv"
 * @return TLV interface
 */
const btstack_tlv_t * btstack_tlv_amigaos4_init_instance(
    btstack_tlv_amigaos4_t *context, const char *db_path);

/**
 * @brief Free TLV entries and close file
 * @param context
 */
void btstack_tlv_amigaos4_deinit(btstack_tlv_amigaos4_t *context);

#if defined __cplusplus
}
#endif

#endif /* BTSTACK_TLV_AMIGAOS4_H */
