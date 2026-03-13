# Makefile for BTstack AmigaOS 4 USB port
#
# Produces libbtstack_amigaos4.a — a static library linked into bluetooth.library
#
# Build (Docker):
#   wsl sh -c "docker run --rm -v /mnt/w/Code/amiga/antigravity:/src \
#     -w /src/projects/AmigaBTStack/BTstack/port/amigaos4-usb \
#     walkero/amigagccondocker:os4-gcc11 make clean"
#   wsl sh -c "docker run --rm -v /mnt/w/Code/amiga/antigravity:/src \
#     -w /src/projects/AmigaBTStack/BTstack/port/amigaos4-usb \
#     walkero/amigagccondocker:os4-gcc11 make -j\$$(nproc) all"

CC = ppc-amigaos-gcc
AR = ppc-amigaos-ar
RANLIB = ppc-amigaos-ranlib

BTSTACK_ROOT = ../..

# AmigaBTStack include path (for bt_hci.h)
# SDK headers are in the compiler's default search path (-mcrt=newlib adds them)
PROJECT_INCLUDE = ../../../include

TARGET = libbtstack_amigaos4.a
BUILD_DIR = build

# ============================================================
# Source files — only what we need, no audio/mesh/UART
# ============================================================

# BTstack core
CORE_SRC = \
	btstack_memory.c \
	btstack_linked_list.c \
	btstack_linked_queue.c \
	btstack_memory_pool.c \
	btstack_run_loop.c \
	btstack_run_loop_base.c \
	btstack_util.c \
	btstack_tlv.c \
	btstack_tlv_none.c \
	btstack_crypto.c \
	btstack_hid.c \
	btstack_hid_parser.c \
	btstack_ring_buffer.c \
	btstack_fsm.c \
	btstack_hsm.c \
	ad_parser.c

# HCI + L2CAP
HCI_SRC = \
	hci.c \
	hci_cmd.c \
	hci_dump.c \
	hci_event.c \
	hci_event_builder.c \
	l2cap.c \
	l2cap_signaling.c

# Classic profiles
CLASSIC_SRC = \
	sdp_util.c \
	sdp_server.c \
	sdp_client.c \
	sdp_client_rfcomm.c \
	rfcomm.c \
	spp_server.c \
	device_id_server.c \
	gatt_sdp.c \
	bnep.c \
	hid_device.c \
	hid_host.c \
	btstack_link_key_db_tlv.c \
	goep_client.c \
	goep_server.c \
	obex_iterator.c \
	obex_message_builder.c \
	obex_parser.c \
	obex_srm_client.c \
	obex_srm_server.c

# BLE
BLE_SRC = \
	att_db.c \
	att_dispatch.c \
	att_server.c \
	gatt_client.c \
	le_device_db_tlv.c \
	sm.c

# AmigaOS 4 platform
PLATFORM_SRC = \
	btstack_run_loop_amigaos4.c \
	hci_transport_h2_amigaos4.c \
	btstack_tlv_amigaos4.c \
	hci_dump_amigaos4.c \
	hal_time_ms_amigaos4.c \
	hal_cpu_amigaos4.c \
	hal_led_amigaos4.c

# 3rd party
THIRDPARTY_SRC = \
	rijndael.c \
	uECC.c

# ============================================================
# All sources
# ============================================================
ALL_SRC = $(CORE_SRC) $(HCI_SRC) $(CLASSIC_SRC) $(BLE_SRC) \
          $(PLATFORM_SRC) $(THIRDPARTY_SRC)

ALL_OBJ = $(addprefix $(BUILD_DIR)/, $(ALL_SRC:.c=.o))

# ============================================================
# VPATH — where to find .c files
# ============================================================
VPATH += $(BTSTACK_ROOT)/src
VPATH += $(BTSTACK_ROOT)/src/ble
VPATH += $(BTSTACK_ROOT)/src/classic
VPATH += $(BTSTACK_ROOT)/platform/amigaos4
VPATH += $(BTSTACK_ROOT)/platform/embedded
VPATH += $(BTSTACK_ROOT)/3rd-party/rijndael
VPATH += $(BTSTACK_ROOT)/3rd-party/micro-ecc

# ============================================================
# Compiler flags
# ============================================================
CFLAGS = -O2 -std=c99 -Wall -Wno-unused-parameter -Wno-sign-compare
CFLAGS += -mcrt=newlib
CFLAGS += -fno-tree-loop-distribute-patterns

# Include paths
CFLAGS += -I.
CFLAGS += -I$(BTSTACK_ROOT)/src
CFLAGS += -I$(BTSTACK_ROOT)/src/ble
CFLAGS += -I$(BTSTACK_ROOT)/src/classic
CFLAGS += -I$(BTSTACK_ROOT)/platform/amigaos4
CFLAGS += -I$(BTSTACK_ROOT)/platform/embedded
CFLAGS += -I$(BTSTACK_ROOT)/3rd-party/micro-ecc
CFLAGS += -I$(BTSTACK_ROOT)/3rd-party/rijndael
CFLAGS += -I$(PROJECT_INCLUDE)

# ============================================================
# Targets
# ============================================================
.PHONY: all clean

all: $(BUILD_DIR) $(TARGET)

$(TARGET): $(ALL_OBJ)
	$(AR) rcs $@ $^
	$(RANLIB) $@
	@echo "=== Built $(TARGET) ($(words $(ALL_OBJ)) objects) ==="

$(BUILD_DIR):
	mkdir -p $(BUILD_DIR)

$(BUILD_DIR)/%.o: %.c | $(BUILD_DIR)
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -rf $(BUILD_DIR) $(TARGET)

# ============================================================
# Dependency info
# ============================================================
-include $(ALL_OBJ:.o=.d)
