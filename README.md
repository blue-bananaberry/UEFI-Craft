# UEFI-Craft (3D Voxel Sandbox for UEFI)

A 16KB bare-metal 3D Minecraft-inspired voxel sandbox game written from scratch for **UEFI** (Unified Extensible Firmware Interface) — running directly on hardware without an operating system, GPU drivers, or external graphics APIs.

![Gameplay](Gameplay.webp)

## Features

* **Pure Software 3D Rendering:** Perspective-correct textured voxel engine running entirely on the CPU via UEFI Graphics Output Protocol (`GOP`).
* **High Performance (Tested: stable 60fps on 2350M):** Internal rendering at **320×180** with integer upscaling, hidden face culling, and optimized framebuffer memory writes.
* **Procedural World Generation:** Generates a `64×64×24` voxel world with terrain elevation, trees, sand beaches, water pools, and underground stone layers. Press `R` anytime to regenerate a new world.
* **Interactive Sandbox Gameplay:** Full 3D movement, jumping, collision detection, raycast block targeting, and building/breaking mechanics with **9 different block types**.
* **Native Mouse & Keyboard Input:** Smooth camera look and block interaction using standard UEFI input protocols (`SimpleTextInput` / `SimplePointer`).

## Screenshots

![World Generation](screen2.jpg)   
*World generation screenshot*

![Building](screen1.jpg)
*Building screenshot*

## Controls

| Key / Input | Action |
| :--- | :--- |
| **`W` `A` `S` `D`** | Move |
| **`Space`** | Jump |
| **`Mouse Move`** | Look around |
| **`Left Click (LMB)`** | Break block |
| **`Right Click (RMB)`** | Place block |
| **`1` – `9`** | Select block slot in hotbar |
| **`R`** | Regenerate world |

## How to Run

### Option 1: Real Hardware (USB Flash Drive)
1. Use any USB drive formatted as FAT32 (or FAT16/FAT12), or if your drive uses a different file system, format it to **FAT**.
2. Create the directory structure `/EFI/BOOT/` on the drive.
3. Download `BOOTX64.EFI` from the [Releases](../../releases) page and place it into `/EFI/BOOT/BOOTX64.EFI`.
4. Reboot your PC, disable **Secure Boot** in BIOS/UEFI settings, and boot from the USB drive.

### Option 2: QEMU Emulator (with OVMF)
> **Note on Mouse Support in QEMU:** Standard Ubuntu/Debian `OVMF` builds often omit the USB mouse driver (`UsbMouseDxe`) by default. If the mouse doesn't respond in QEMU, load a UEFI USB mouse driver (`load UsbMouseDxe.efi` followed by `connect -r` in the UEFI Shell) before launching `BOOTX64.EFI`. Also, on Linux with Wayland, forcing `GDK_BACKEND=x11` prevents cursor-grabbing issues when rotating the camera.

```bash
GDK_BACKEND=x11 qemu-system-x86_64 \
  -drive if=pflash,format=raw,readonly=on,file=/usr/share/ovmf/OVMF.fd \
  -drive format=raw,file=fat:rw:./esp \
  -device qemu-xhci \
  -device usb-mouse \
  -m 512M
```
*(Place `BOOTX64.EFI` inside `./esp/EFI/BOOT/` before running the command).*

## Technical Details
* **Target Architecture:** x86_64 UEFI
* **Internal Resolution:** 320×180 (scaled to native GOP display mode)
* **World Size:** 64 × 64 × 24 voxels (98,304 blocks)
* **Frame Rate:** Locked/targeted at 60 FPS logic tick (capable of 130+ FPS uncapped on modern x86 CPUs)


## Building

### Prerequisites
* **Clang** and **LLD** (`clang`,`lld`)
* UEFI headers (`gnu-efi` package for `/usr/include/efi`)
   On Debian/Ubuntu/Linux Mint, you can install everything with:
  ```bash
  sudo apt install clang lld gnu-efi
  ```
  ### Compile
  Run the following command to build `BOOTX64.EFI`:
  ```bash
  clang -target x86_64-unknown-windows -ffreestanding -nostdlib -fshort-wchar -mno-red-zone   -I. -I/usr/include/efi -I/usr/include/efi/x86_64 -O2 -fuse-ld=lld -Wl,-subsystem:efi_application -Wl,-entry:efi_main Minecraft.c -o BOOTX64.EFI
  ```
