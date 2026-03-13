# BTstack AmigaOS 4 USB Port

BTstack compiled as a static library for AmigaOS 4.1, targeting USB Bluetooth
dongles via the AmigaBTStack USBFD.

## Building

```sh
# From Docker (cross-compile)
wsl sh -c "docker run --rm -v /mnt/w/Code/amiga/antigravity:/src \
  -w /src/projects/AmigaBTStack/BTstack/port/amigaos4-usb \
  walkero/amigagccondocker:os4-gcc11 make clean"
wsl sh -c "docker run --rm -v /mnt/w/Code/amiga/antigravity:/src \
  -w /src/projects/AmigaBTStack/BTstack/port/amigaos4-usb \
  walkero/amigagccondocker:os4-gcc11 make -j\$(nproc) all"
```

## Output

`libbtstack_amigaos4.a` — static library linked into `bluetooth.library`.

## Platform files

All AmigaOS-specific implementations are in `platform/amigaos4/`:

| File | Purpose |
|------|---------|
| `btstack_run_loop_amigaos4.c` | Exec signal + timer.device run loop |
| `hci_transport_h2_amigaos4.c` | HCI via shared ring buffer with USBFD |
| `btstack_tlv_amigaos4.c` | Paired device TLV storage (file-based) |
| `hci_dump_amigaos4.c` | HCI packet logging |
| `hal_time_ms_amigaos4.c` | Millisecond clock via ReadEClock |
| `hal_cpu_amigaos4.c` | IRQ stubs (no-ops) |
| `hal_led_amigaos4.c` | LED stub (no-op) |
