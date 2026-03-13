/*
 * btstack_config.h — BTstack configuration for AmigaOS 4 + USB dongle port
 *
 * Documentation: https://bluekitchen-gmbh.com/btstack/#how_to/
 */

#ifndef BTSTACK_CONFIG_H
#define BTSTACK_CONFIG_H

/* ── Platform features ── */
#define HAVE_ASSERT
#define HAVE_MALLOC
#define HAVE_EMBEDDED_TIME_MS

/* ── BTstack protocol features ── */
#define ENABLE_CLASSIC
#define ENABLE_BLE
#define ENABLE_LE_CENTRAL
#define ENABLE_LE_PERIPHERAL
#define ENABLE_LE_SECURE_CONNECTIONS
#define ENABLE_CROSS_TRANSPORT_KEY_DERIVATION
#define ENABLE_L2CAP_ENHANCED_RETRANSMISSION_MODE
#define ENABLE_L2CAP_LE_CREDIT_BASED_FLOW_CONTROL_MODE

/* ── Crypto ── */
#define ENABLE_SOFTWARE_AES128
#define ENABLE_MICRO_ECC_FOR_LE_SECURE_CONNECTIONS

/* ── Logging (disable for release builds) ── */
#define ENABLE_LOG_ERROR
#define ENABLE_LOG_INFO
#define ENABLE_PRINTF_HEXDUMP

/* ── Buffer sizes ── */
#define HCI_ACL_PAYLOAD_SIZE            (1691 + 4)
#define HCI_INCOMING_PRE_BUFFER_SIZE    14  /* sizeof BNEP header, avoid memcpy */

/* ── Device database ── */
#define NVM_NUM_DEVICE_DB_ENTRIES       16
#define NVM_NUM_LINK_KEYS               16

/* ── SCO (future audio support) ── */
#define ENABLE_SCO_OVER_HCI

#endif /* BTSTACK_CONFIG_H */
