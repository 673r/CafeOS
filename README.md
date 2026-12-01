# CafeOS (Wii Edition)

A dedicated, clean-room **Wii-style Linux Console Appliance OS** designed to turn old PCs (and QEMU VMs) directly into a standalone console—no desktop environment, no terminal prompt, no login screen.

## Features (Phase 1)
- **MUFO2-Isolated Tooling:** All Colima, Lima, Docker, and build artifacts live strictly inside `/Volumes/MUFO2/CafeOS/.tooling` and `/Volumes/MUFO2/CafeOS/build`. Nothing is written to `/` or `~`.
- **Direct-to-Console Boot:** Minimal Debian appliance (`systemd` + `cage` Wayland kiosk) masking `getty@tty1` and launching `cafeos-shell` fullscreen.
- **Clean-Room Wii System Menu (`shell/`):**
  - Health & Safety boot screen
  - 4x3 Channel Grid (Disc Channel, Game Library, Avatar Plaza, Wiimote & Sync, BYO-NAND Loader, System Settings) with 3 pages
  - Curved bottom metallic dock with live clock, circular **Wii** settings button, and **Message Board** envelope button
  - Custom P1 blue pointer cursor + synthesized PCM chimes & ambient pad via SDL2
  - Real Linux system controls (`NetworkManager`, `BlueZ`, `PipeWire`, `UDisks2`, `systemd` power controls)
  - Dolphin core integration for `.rvz`, `.wbfs`, `.iso`, `.gcm`, `.dol`, `.elf` titles and legal user-supplied BYO-NAND dumps.

## Usage

### 1. Start isolated Docker / Colima on MUFO2
```bash
./scripts/colima-up.sh
```

### 2. Build the OS image (`arm64` for fast Apple Silicon QEMU HVF dev)
```bash
./scripts/build-os.sh
```
For old x86_64 PCs (`amd64` UEFI GPT image):
```bash
ARCH=amd64 ./scripts/build-os.sh
```

### 3. Boot in QEMU
Interactive GUI window (Cocoa + CoreAudio + USB tablet pointer):
```bash
./scripts/run-qemu.sh
```
Automated headless boot & framebuffer screenshot verification:
```bash
./scripts/run-qemu.sh --headless-verify
```

### Adding Games or Legal User NAND
- Copy `.rvz` / `.iso` / `.wbfs` / `.gcm` files to `/var/lib/cafeos/games` inside the image or plug in a USB drive.
- Optional legal user NAND dump: place in `/var/lib/cafeos/nand`.
