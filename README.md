# CafeOS (Wii Edition)

CafeOS is an open-source, **Dolphin-powered Wii Console Operating System** built on a minimal, kiosk-hardened Debian ARM64 base (`systemd` + `cage` Wayland + Dolphin Engine). When staged with a user-supplied clean-room Wii NAND, powering on a **Raspberry Pi 4 / Pi 5** (or Mac/PC) boots in ~4 seconds straight into the Wii System Menu—with no desktop environment, no shell prompt, and no Linux UI overhead.

## Supported Hardware
- **Raspberry Pi 4 / Pi 5 / CM4 / CM5 (ARM64):** Hardware `vc4-kms-v3d` DRM/KMS + Mesa V3DV Vulkan (`broadcom_icd`) and OpenGL ES 3.1, onboard Broadcom Wi-Fi (`brcmfmac`) & Bluetooth (`BCM4345C0.hcd` via `bluez-firmware`, `dtparam=krnbt=on`), automatic USB flash drive mounting (`/media/games` or label `CAFEOS_GAMES`), and a ready-to-flash MBR SD card builder.
- **Apple Silicon Mac (UTM VirGL / Venus):** Native ARM64 HVF virtualization with `virtio-gpu-gl-pci` Venus/Vulkan + Hybrid Ubershaders, `intel-hda` + PipeWire audio, DualShock/Xbox host gamepad bridge (`cafeos-pad-host.swift`), and 1:1 mouse IR tracking.
- **Generic x86_64 / ARM64 PCs & USB Adapters:** Intel (`iwlwifi`), Realtek (`rtl_bt` / Wi-Fi), Atheros, MediaTek firmware, and `exfatprogs` built-in.

## Plug-and-Play Controller & Motion Support
All permissions (`51-wiimote.rules`) and kernel drivers (`cafeos-wii.conf`) are preconfigured out of the box:

| Controller | Connection | Features |
|---|---|---|
| **Nintendo Wii Remote / MotionPlus + Nunchuk** | Bluetooth (`1+2` or Sync) / DolphinBar | Native BT continuous scanning, Nunchuk, MotionPlus, Speaker, Rumble, Sensor Bar IR |
| **Nintendo GameCube Controller USB Adapter** | USB (`057e:0337`) | Native 4-port GameCube controller & rumble |
| **Sony DualShock 3 / 4 & PS5 DualSense / Edge** | Bluetooth / USB | Auto 6-axis Gyro/Accel motion + Motion-to-IR aiming (`R3` recenter), Nunchuk, Rumble |
| **Nintendo Switch Pro Controller & Joy-Con L/R** | Bluetooth / USB | Auto 6-axis Gyro/Accel motion + Motion-to-IR aiming (`R3` recenter), Nunchuk, Rumble |
| **Xbox 360 / One / Series X\|S, 8BitDo, Logitech** | Bluetooth / USB | Right-stick 1:1 IR pointer, Shake, Nunchuk (Left Stick + triggers), Rumble |
| **Mouse + Keyboard** | USB / Virtual Tablet | 1:1 calibrated IR cursor, Click = `A`, Right Click = `B`, `F2` = HOME Menu |

> When a real Bluetooth adapter (`hci*`) is present with no SDL gamepads connected (or when a real Wii Remote / DolphinBar is connected), all 4 slots default to Real Wii Remote (`Source = 2`). When SDL gamepads are connected first, empty remaining slots (`P2..P4`) stay open for real Wii Remotes simultaneously.

## Usage

### 1. Start Isolated Docker / Colima (macOS)
```bash
./scripts/colima-up.sh
```

### 2. Build Base OS Rootfs (`arm64` or `amd64`)
```bash
./scripts/build-os.sh
# or for x86_64 PCs:
ARCH=amd64 ./scripts/build-os.sh
```

### 3. Stage Your Legal Wii NAND & HD Textures (Clean-Room BYO-NAND)
Place your decrypted NUSGet titles in `~/Downloads/NUSGet Downloads` (and optional `.wad` channels such as `Open Homebrew Channel (OHBC).wad` in `games/`):
```bash
./scripts/inject-byo-nand.sh
```
*(Automatically optimizes 4K Wii Menu textures to fit mobile/SBC VRAM cleanly without stutter.)*

### 4. Boot in UTM (Apple Silicon) or QEMU
```bash
./scripts/run-utm.sh
# or headless QEMU automated verification:
./scripts/run-qemu.sh --nand-verify
```

### 5. Build & Flash Raspberry Pi 4 / Pi 5 SD Card Image
```bash
./scripts/build-rpi-image.sh
```
Flash `build/out/arm64/cafeos-rpi-arm64.img` to a microSD card using Raspberry Pi Imager ("Use custom") or `dd`. Drop `.rvz` / `.wbfs` / `.iso` game images onto a USB drive (auto-mounted at `/media/games`, optionally labeled `CAFEOS_GAMES`), into `/var/lib/cafeos/games` on the SD card, or into `games/` for UTM/QEMU.
