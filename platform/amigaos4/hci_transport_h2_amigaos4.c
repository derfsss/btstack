/*
 * Copyright (C) 2026 AmigaBTStack Contributors
 * BSD-3-Clause — see LICENSE in project root
 *
 * hci_transport_h2_amigaos4.c
 *
 * BTstack HCI transport using shared ring buffers to communicate with
 * bluetooth.usbfd. No direct USB I/O — the USBFD handles that.
 *
 * Communication protocol:
 *   - Library writes to ht_TxRing[], signals USBFD via ht_FDSigBit
 *   - USBFD writes to ht_RxRing[], signals library via ht_LibSigBit
 *   - Shared state found via FindSemaphore("BT_HCI_Transport")
 */

#define BTSTACK_FILE__ "hci_transport_h2_amigaos4.c"

#include "btstack_config.h"
#include "btstack_debug.h"
#include "btstack_run_loop.h"
#include "btstack_run_loop_amigaos4.h"
#include "hci.h"
#include "hci_transport.h"

#include <proto/exec.h>
#include <string.h>

#include "bt_hci.h"

/* ── State ── */

static struct HCI_Transport *transport;
static void (*packet_handler)(uint8_t packet_type, uint8_t *packet, uint16_t size);
static btstack_data_source_t hci_data_source;
static bool transport_open;

/* ── Data source poll callback ── */

static void hci_transport_amigaos4_process(btstack_data_source_t *ds,
                                            btstack_data_source_callback_type_t type){
    (void)ds;
    (void)type;

    if (!transport || !transport->ht_Active) return;
    if (!packet_handler) return;

    /* Drain all available packets from the rx ring */
    while (!hci_ring_empty(transport->ht_RxHead, transport->ht_RxTail)){
        struct HCI_Packet *pkt = &transport->ht_RxRing[transport->ht_RxTail];
        uint8_t pkt_type = pkt->hp_Type;
        uint16_t pkt_len = pkt->hp_Length;

        /* Deliver to BTstack */
        packet_handler(pkt_type, pkt->hp_Data, pkt_len);

        /* Advance tail */
        transport->ht_RxTail = hci_ring_next(transport->ht_RxTail);
    }
}

/* ── hci_transport_t methods ── */

static void hci_transport_amigaos4_init(const void *transport_config){
    (void)transport_config;
    transport = NULL;
    packet_handler = NULL;
    transport_open = false;
}

static int hci_transport_amigaos4_open(void){
    /* Find the shared transport structure */
    IExec->Forbid();
    struct SignalSemaphore *sem = IExec->FindSemaphore(HCI_TRANSPORT_SEMAPHORE);
    IExec->Permit();

    if (!sem){
        log_error("HCI transport semaphore '%s' not found", HCI_TRANSPORT_SEMAPHORE);
        return -1;
    }

    transport = (struct HCI_Transport *)sem;

    /* Register library task info */
    IExec->ObtainSemaphore(&transport->ht_Lock);
    transport->ht_LibTask = IExec->FindTask(NULL);
    transport->ht_LibSigBit = IExec->AllocSignal(-1);
    if (transport->ht_LibSigBit < 0){
        IExec->ReleaseSemaphore(&transport->ht_Lock);
        log_error("AllocSignal failed for HCI rx");
        transport = NULL;
        return -1;
    }
    transport->ht_Active = TRUE;
    IExec->ReleaseSemaphore(&transport->ht_Lock);

    /* Tell the run loop to include our rx signal in Wait() */
    uint32_t rx_mask = 1UL << transport->ht_LibSigBit;
    btstack_run_loop_amigaos4_set_external_signals(rx_mask);

    /* Register a data source so we get polled when rx signal fires */
    btstack_run_loop_set_data_source_handler(&hci_data_source, hci_transport_amigaos4_process);
    btstack_run_loop_enable_data_source_callbacks(&hci_data_source, DATA_SOURCE_CALLBACK_POLL);
    btstack_run_loop_add_data_source(&hci_data_source);

    transport_open = true;
    log_info("HCI transport open, sig bit %d", transport->ht_LibSigBit);
    return 0;
}

static int hci_transport_amigaos4_close(void){
    if (!transport) return 0;

    btstack_run_loop_remove_data_source(&hci_data_source);
    btstack_run_loop_amigaos4_set_external_signals(0);

    IExec->ObtainSemaphore(&transport->ht_Lock);
    transport->ht_Active = FALSE;

    /* Signal USBFD to shut down */
    if (transport->ht_FDTask && transport->ht_FDShutdownBit >= 0){
        IExec->Signal(transport->ht_FDTask,
                      1UL << transport->ht_FDShutdownBit);
    }

    /* Free our signal bit */
    if (transport->ht_LibSigBit >= 0){
        IExec->FreeSignal(transport->ht_LibSigBit);
        transport->ht_LibSigBit = -1;
    }
    transport->ht_LibTask = NULL;
    IExec->ReleaseSemaphore(&transport->ht_Lock);

    transport = NULL;
    transport_open = false;
    return 0;
}

static void hci_transport_amigaos4_register_packet_handler(
        void (*handler)(uint8_t packet_type, uint8_t *packet, uint16_t size)){
    packet_handler = handler;
}

static int hci_transport_amigaos4_can_send_now(uint8_t packet_type){
    (void)packet_type;
    if (!transport || !transport->ht_Active) return 0;
    return !hci_ring_full(transport->ht_TxHead, transport->ht_TxTail);
}

static int hci_transport_amigaos4_send_packet(uint8_t packet_type,
                                               uint8_t *packet, int size){
    if (!transport || !transport->ht_Active){
        log_error("send_packet: transport not active");
        return -1;
    }

    if (hci_ring_full(transport->ht_TxHead, transport->ht_TxTail)){
        log_error("send_packet: tx ring full");
        return -1;
    }

    /* Write packet into the ring */
    struct HCI_Packet *slot = &transport->ht_TxRing[transport->ht_TxHead];
    slot->hp_Type = packet_type;
    slot->hp_Length = (UWORD)size;
    memcpy(slot->hp_Data, packet, size);

    /* Advance head */
    transport->ht_TxHead = hci_ring_next(transport->ht_TxHead);

    /* Signal USBFD that data is available */
    if (transport->ht_FDTask && transport->ht_FDSigBit >= 0){
        IExec->Signal(transport->ht_FDTask,
                      1UL << transport->ht_FDSigBit);
    }

    return 0;
}

/* ── Singleton ── */

static const hci_transport_t hci_transport_amigaos4 = {
    /* .name                    */ "H2_AMIGAOS4",
    /* .init                    */ &hci_transport_amigaos4_init,
    /* .open                    */ &hci_transport_amigaos4_open,
    /* .close                   */ &hci_transport_amigaos4_close,
    /* .register_packet_handler */ &hci_transport_amigaos4_register_packet_handler,
    /* .can_send_packet_now     */ &hci_transport_amigaos4_can_send_now,
    /* .send_packet             */ &hci_transport_amigaos4_send_packet,
    /* .set_baudrate            */ NULL,
    /* .reset_link              */ NULL,
    /* .set_sco_config          */ NULL,
};

const hci_transport_t * hci_transport_amigaos4_instance(void){
    return &hci_transport_amigaos4;
}
