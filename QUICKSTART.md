# CafeOS Quick Start

## 🚀 Get Started in 3 Steps

### 1. Start Docker

```bash
make docker-build
make docker-up
```

### 2. Build the System

```bash
make buildroot-config
make buildroot-build
```

 The first build takes 2-4 hours. Grab a coffee!

### 3. Write to SD Card

```bash
# On macOS
diskutil list
diskutil unmountDisk /dev/diskX
sudo dd if=buildroot/output/images/sdcard.img of=/dev/rdiskX bs=4m
diskutil eject /dev/diskX
```

### 4. Insert into Raspberry Pi and Boot

Insert the SD card into the RPi 4, connect HDMI and power. CafeOS will boot automatically!

## Usage

- **← → ↑ ↓**: Navigation
- **Enter**: Launch application
- **Gamepad**: Supported

## Detailed Information

- Full documentation: `README.md`
- Build guide: `docs/BUILD_GUIDE.md`
- Shell development: `src/shell/`
- Wii U emulation: `docs/WIIU_EMULATION.md`

## Important Notes

1. **Raspberry Pi 4** required (3B+ not tested)
2. Use **at least 8GB SD card**
3. **HDMI connection** mandatory (for first boot)
4. Build with **Docker on macOS**

## Having Issues?

```bash
# Check Docker logs
docker-compose logs

# Connect to container
make docker-shell

# Clean Buildroot
make clean
```

For more help, see `README.md` file.