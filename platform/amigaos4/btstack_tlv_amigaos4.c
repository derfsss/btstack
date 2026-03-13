/*
 * Copyright (C) 2026 AmigaBTStack Contributors
 * BSD-3-Clause — see LICENSE in project root
 *
 * btstack_tlv_amigaos4.c
 *
 * Tag-Length-Value persistent storage for AmigaOS 4.
 * Uses standard C stdio (fopen/fread/fwrite) via newlib.
 *
 * File format is identical to btstack_tlv_posix.c:
 *   Header: 8 bytes — "BTstack\0" magic + status byte
 *   Entries: [4-byte tag BE][4-byte len BE][data...]
 *   Delete: entry with len==0 removes the tag
 *
 * All entries are kept in an in-memory linked list for fast lookup.
 * The file is an append-only log; on init or when the log grows too
 * large, it is compacted by rewriting only live entries.
 */

#define BTSTACK_FILE__ "btstack_tlv_amigaos4.c"

#include "btstack_tlv.h"
#include "btstack_tlv_amigaos4.h"
#include "btstack_debug.h"
#include "btstack_util.h"

#include <stdlib.h>
#include <string.h>

#define BTSTACK_TLV_HEADER_LEN 8
#define MAX_TLV_VALUE_SIZE     2048

static const char *btstack_tlv_header_magic = "BTstack";

#define DUMMY_SIZE 4
typedef struct tlv_entry {
    void     *next;
    uint32_t  tag;
    uint32_t  len;
    uint8_t   value[DUMMY_SIZE];
} tlv_entry_t;

/* ── File helpers ── */

static void btstack_tlv_amigaos4_append_tag(btstack_tlv_amigaos4_t *self,
                                              uint32_t tag,
                                              const uint8_t *data,
                                              uint32_t data_size){
    if (!self->file) return;

    uint8_t header[8];
    big_endian_store_32(header, 0, tag);
    big_endian_store_32(header, 4, data_size);
    size_t written = fwrite(header, 1, sizeof(header), self->file);
    if (written != sizeof(header)) return;
    if (data_size > 0){
        size_t written_val = fwrite(data, 1, data_size, self->file);
        if (written_val != data_size) return;
    }
    fflush(self->file);
}

/* ── Linked list lookup ── */

static tlv_entry_t * btstack_tlv_amigaos4_find_entry(btstack_tlv_amigaos4_t *self,
                                                       uint32_t tag){
    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it, &self->entry_list);
    while (btstack_linked_list_iterator_has_next(&it)){
        tlv_entry_t *entry = (tlv_entry_t *)btstack_linked_list_iterator_next(&it);
        if (entry->tag == tag) return entry;
    }
    return NULL;
}

/* ── TLV interface: get_tag ── */

static int btstack_tlv_amigaos4_get_tag(void *context, uint32_t tag,
                                          uint8_t *buffer, uint32_t buffer_size){
    btstack_tlv_amigaos4_t *self = (btstack_tlv_amigaos4_t *)context;
    tlv_entry_t *entry = btstack_tlv_amigaos4_find_entry(self, tag);
    if (!entry) return 0;
    if (!buffer) return entry->len;
    uint32_t copy_len = btstack_min(buffer_size, entry->len);
    memcpy(buffer, entry->value, copy_len);
    return copy_len;
}

/* ── TLV interface: store_tag ── */

static int btstack_tlv_amigaos4_store_tag(void *context, uint32_t tag,
                                            const uint8_t *data, uint32_t data_size){
    btstack_tlv_amigaos4_t *self = (btstack_tlv_amigaos4_t *)context;
    btstack_assert(data_size <= MAX_TLV_VALUE_SIZE);

    /* Remove old entry */
    tlv_entry_t *old = btstack_tlv_amigaos4_find_entry(self, tag);
    if (old){
        btstack_linked_list_remove(&self->entry_list, (btstack_linked_item_t *)old);
        free(old);
    }

    /* Create new entry */
    uint32_t entry_size = sizeof(tlv_entry_t) - DUMMY_SIZE + data_size;
    tlv_entry_t *entry = (tlv_entry_t *)malloc(entry_size);
    if (!entry) return -1;
    memset(entry, 0, entry_size);
    entry->tag = tag;
    entry->len = data_size;
    memcpy(entry->value, data, data_size);
    btstack_linked_list_add(&self->entry_list, (btstack_linked_item_t *)entry);

    /* Append to file */
    btstack_tlv_amigaos4_append_tag(self, tag, data, data_size);
    return 0;
}

/* ── TLV interface: delete_tag ── */

static void btstack_tlv_amigaos4_delete_tag(void *context, uint32_t tag){
    btstack_tlv_amigaos4_t *self = (btstack_tlv_amigaos4_t *)context;
    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it, &self->entry_list);
    while (btstack_linked_list_iterator_has_next(&it)){
        tlv_entry_t *entry = (tlv_entry_t *)btstack_linked_list_iterator_next(&it);
        if (entry->tag != tag) continue;
        btstack_linked_list_iterator_remove(&it);
        free(entry);
        /* Write delete marker (len=0) */
        btstack_tlv_amigaos4_append_tag(self, tag, NULL, 0);
        return;
    }
}

/* ── Read existing DB from file ── */

static int btstack_tlv_amigaos4_read_db(btstack_tlv_amigaos4_t *self){
    self->file = fopen(self->db_path, "r+");
    uint8_t header[BTSTACK_TLV_HEADER_LEN];

    if (self->file){
        size_t read_count = fread(header, 1, BTSTACK_TLV_HEADER_LEN, self->file);
        int valid = 0;
        if (read_count == BTSTACK_TLV_HEADER_LEN){
            if (memcmp(header, btstack_tlv_header_magic,
                       strlen(btstack_tlv_header_magic)) == 0){
                log_info("BTstack TLV magic found in %s", self->db_path);

                while (1){
                    uint8_t entry_header[8];
                    size_t er = fread(entry_header, 1, sizeof(entry_header), self->file);
                    if (er == 0){ valid = 1; break; }
                    if (er != sizeof(entry_header)) break;

                    uint32_t tag = big_endian_read_32(entry_header, 0);
                    uint32_t len = big_endian_read_32(entry_header, 4);
                    if (len > MAX_TLV_VALUE_SIZE) break;

                    tlv_entry_t *new_entry = NULL;
                    if (len > 0){
                        new_entry = (tlv_entry_t *)malloc(
                            sizeof(tlv_entry_t) - DUMMY_SIZE + len);
                        if (!new_entry) return -1;
                        new_entry->tag = tag;
                        new_entry->len = len;
                        size_t vr = fread(new_entry->value, 1, len, self->file);
                        if (vr != len){ free(new_entry); break; }
                    }

                    /* Remove old entry with same tag */
                    tlv_entry_t *old = btstack_tlv_amigaos4_find_entry(self, tag);
                    if (old){
                        btstack_linked_list_remove(&self->entry_list,
                                                    (btstack_linked_item_t *)old);
                        free(old);
                    }

                    if (new_entry){
                        btstack_linked_list_add(&self->entry_list,
                                                 (btstack_linked_item_t *)new_entry);
                    }
                }
            }
        }
        if (!valid){
            log_info("TLV file invalid, re-creating");
            fclose(self->file);
            self->file = NULL;
        }
    }

    if (!self->file){
        /* Create / truncate */
        self->file = fopen(self->db_path, "w+");
        if (!self->file){
            log_error("Cannot create TLV file %s", self->db_path);
            return -1;
        }
        memset(header, 0, sizeof(header));
        strcpy((char *)header, btstack_tlv_header_magic);
        fwrite(header, 1, sizeof(header), self->file);

        /* Rewrite all live entries */
        btstack_linked_list_iterator_t it;
        btstack_linked_list_iterator_init(&it, &self->entry_list);
        while (btstack_linked_list_iterator_has_next(&it)){
            tlv_entry_t *entry = (tlv_entry_t *)btstack_linked_list_iterator_next(&it);
            btstack_tlv_amigaos4_append_tag(self, entry->tag,
                                             entry->value, entry->len);
        }
        fflush(self->file);
    }
    return 0;
}

/* ── Vtable ── */

static const btstack_tlv_t btstack_tlv_amigaos4 = {
    &btstack_tlv_amigaos4_get_tag,
    &btstack_tlv_amigaos4_store_tag,
    &btstack_tlv_amigaos4_delete_tag,
};

/* ── Public API ── */

const btstack_tlv_t * btstack_tlv_amigaos4_init_instance(
        btstack_tlv_amigaos4_t *self, const char *db_path){
    memset(self, 0, sizeof(btstack_tlv_amigaos4_t));
    self->db_path = db_path;

    if (db_path != NULL){
        btstack_tlv_amigaos4_read_db(self);
    }
    return &btstack_tlv_amigaos4;
}

void btstack_tlv_amigaos4_deinit(btstack_tlv_amigaos4_t *self){
    /* Free all entries */
    btstack_linked_list_iterator_t it;
    btstack_linked_list_iterator_init(&it, &self->entry_list);
    while (btstack_linked_list_iterator_has_next(&it)){
        tlv_entry_t *entry = (tlv_entry_t *)btstack_linked_list_iterator_next(&it);
        btstack_linked_list_iterator_remove(&it);
        free(entry);
    }
    if (self->file){
        fclose(self->file);
        self->file = NULL;
    }
}
