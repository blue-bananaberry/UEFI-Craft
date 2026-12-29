# UEFI-Craft

A tiny 16KB voxel sandbox that runs straight from your motherboard firmware before any OS boots. No drivers, no external libraries, just C and UEFI protocols.

![Gameplay](Gameplay.webp)

## What it does
* **CPU raycaster:** Renders a textured 3D voxel world on the processor and pushes pixels directly to the GOP framebuffer.
* **Performance:** Runs at 320x180 and upscales to your screen. Hits 60 FPS on an older i3-2350M.
* **Random maps:** Generates 64x64x24 chunks with stone layers, water, beaches, and trees.
* **Basic sandbox:** Walk, jump, look around, and place or break 9 types of blocks.

## Controls
* `WASD` - move
* `Space` - jump
* `Mouse` - look around
* `LMB / RMB` - break / place block
* `1-9` - pick block
* `R` - new map

![Generation](screen2.jpg)


![Building](screen1.jpg)

## Running it

### On real hardware
1. Grab a FAT-formatted USB stick.
2. Put `BOOTX64.EFI` (from Releases) into `/EFI/BOOT/BOOTX64.EFI`.
3. Turn off Secure Boot in BIOS and boot from the USB drive.

### In QEMU
Put `BOOTX64.EFI` into `./esp/EFI/BOOT/` and run QEMU with OVMF firmware:

```bash
GDK_BACKEND=x11 qemu-system-x86_64 \
  -drive if=pflash,format=raw,readonly=on,file=/usr/share/ovmf/OVMF.fd \
  -drive format=raw,file=fat:rw:./esp \
  -device qemu-xhci \
  -device usb-mouse \
  -m 512M
```

*Note:* `GDK_BACKEND=x11` helps QEMU grab the mouse properly on Wayland. If the mouse doesn't move at all (common in default Debian/Ubuntu OVMF builds), grab `drivers/UsbMouseDxe.efi` from this repository, place it in `./esp/`, and load it in the UEFI Shell before starting the game:
```bash
load UsbMouseDxe.efi
connect -r
``` 

## Building from source
You only need `clang` and `lld`:

```bash
clang -target x86_64-unknown-windows -ffreestanding -nostdlib -fshort-wchar -mno-red-zone -I. -O2 -fuse-ld=lld -Wl,-subsystem:efi_application -Wl,-entry:efi_main Minecraft.c -o BOOTX64.EFI
```
