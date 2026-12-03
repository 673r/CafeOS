# CafeOS Development

This directory contains repository metadata for CafeOS (Pure Wii NAND Console Appliance).

## Quick Links

- [Main README](../README.md)
- [Changelog](../CHANGELOG.md)
- [License](../LICENSE)

## Architecture Overview

- Minimal Debian ARM64/AMD64 appliance (`systemd` + `cage` Wayland kiosk + Dolphin Engine)
- Direct-to-NAND boot (`0000000100000002`) with clean-room BYO-NAND staging (`tools/install_byo_nand.py`)
- Raspberry Pi 4 / Pi 5 SD card image builder (`scripts/build-rpi-image.sh`)
- Apple Silicon UTM VirGL/Venus bundle runner (`scripts/run-utm.sh`)
- Universal Bluetooth & USB controller / 6-axis motion support (`os/rootfs-overlay/etc/udev/rules.d/51-wiimote.rules`)

## Legal

This project is strictly clean-room and educational. No Nintendo binaries, keys, or game files are included.
