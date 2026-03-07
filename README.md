# CafeOS Linux - Wii U Emulation Edition

**Custom Linux distribution for Raspberry Pi 4 capable of running Wii U games**

CafeOS is a custom Linux distribution built from scratch for Raspberry Pi 4, with no desktop environment, **capable of running Wii U games directly**. The system boots into a native shell inspired by the real Wii U Cafe OS and includes the Cemu emulator.

## 🎯 Features

### System Features
- ✅ **No Desktop**: No X11/Wayland desktop environments, runs directly on EGLFS/DRM
- ✅ **Native Qt Shell**: Grid-based launcher written in C++ and Qt6, Wii U style
- ✅ **Silent Boot**: Kernel messages and logos hidden, custom splash screen only
- ✅ **Auto Launch**: Systemd bypasses login, boots directly to shell
- ✅ **Minimal Size**: Only essential kernel modules and libraries

### Wii U Emulation Features
- 🎮 **Wii U Games**: Supports RPX, WUD, WUX formats
- 🎮 **Cemu Emulator**: Optimized for Raspberry Pi 4
- 🎮 **Game Launcher**: Automatic game scanning and metadata management
- 🎮 **Controller Support**: Keyboard, USB gamepad, Wii U GamePad emulation
- 🎮 **DLC & Updates**: Additional content and update support
- 🎮 **Performance**: 2D games 60 FPS, 3D games 20-45 FPS

## 📁 Project Structure

```
CafeOS/
├── buildroot/                    # Buildroot configuration
│   ├── configs/
│   │   └── cafeos_rpi_defconfig # Main Buildroot defconfig
│   ├── board/raspberrypi/       # Board-specific files
│   │   ├── config.txt           # RPi boot config
│   │   ├── cmdline.txt          # Kernel parameters (silent boot)
│   │   ├── post-build.sh        # Post-build script
│   │   ├── post-image.sh        # Image creation script
│   │   └── genimage-*.cfg       # SD card image configuration
│   ├── package/cemu/            # Cemu emulator package
│   ├── external.desc            # Buildroot external tree definition
│   ├── external.mk              # External makefile
│   └── Config.in                # External config
│
├── src/
│   ├── shell/                   # Native CafeOS Shell (Qt6)
│   │   ├── main.cpp             # Main application entry point
│   │   ├── shellcontroller.h/cpp # Shell controller (C++)
│   │   ├── qml/main.qml         # Main UI (QML)
│   │   ├── CMakeLists.txt       # CMake build file
│   │   └── qml.qrc              # Qt resource file
│   │
│   └── wiiu-launcher/           # Wii U Game Launcher
│       ├── gamemanager.cpp      # Game scanning and management
│       ├── cemubackend.cpp      # Cemu emulator control
│       ├── qml/main.qml         # Wii U style UI
│       └── CMakeLists.txt       # CMake build file
│
├── boot/                        # Boot configuration
│   └── plymouth/
│       └── themes/cafeos/       # Plymouth splash theme
│           ├── cafeos.plymouth
│           ├── cafeos.script
│           └── README.md        # Logo creation instructions
│
├── systemd/                     # Systemd services
│   ├── cafeos-shell.service    # Shell auto-launch service
│   └── wiiu-launcher.service   # Wii U launcher service
│
├── docs/                        # Documentation
│   ├── BUILD_GUIDE.md          # Build guide
│   ├── ARCHITECTURE.md         # System architecture
│   ├── DEVELOPMENT.md          # Development guide
│   └── WIIU_EMULATION.md       # Wii U emulation guide
│
├── Dockerfile                   # Build environment for macOS
├── docker-compose.yml          # Docker Compose configuration
├── Makefile                    # Easy build commands
└── README.md                   # This file
```

## 🚀 Quick Start

### Requirements

- macOS (Intel or Apple Silicon)
- Docker Desktop
- At least 20GB free disk space
- SD card (minimum 8GB)
- Raspberry Pi 4 (4GB or 8GB RAM recommended)

### 1. Start Docker Build Environment

```bash
# Create and start Docker container
docker-compose up -d

# Connect to container
docker-compose exec cafeos-builder bash
```

### 2. Configure Buildroot

Inside container:

```bash
# Define external tree
export BR2_EXTERNAL=/home/builder/cafeos-external

# Load CafeOS defconfig
make cafeos_rpi_defconfig

# (Optional) Customize configuration
make menuconfig
```

### 3. Build the System

```bash
# Full build (first time may take 2-4 hours)
make

# Output files: output/images/sdcard.img
```

### 4. Write to SD Card

On macOS (outside Docker):

```bash
# Find SD card device name
diskutil list

# Unmount SD card
diskutil unmountDisk /dev/diskX

# Write image (caution: use actual device name instead of diskX!)
sudo dd if=buildroot/output/images/sdcard.img of=/dev/rdiskX bs=4m status=progress

# Eject
diskutil eject /dev/diskX
```

### 5. Load Wii U Games

```bash
# Mount SD card and copy games
# Games should go to /opt/cafeos/games/ directory

# Example game structure:
/opt/cafeos/games/
└── SuperMarioMaker/
    ├── code/
    │   └── SuperMarioMaker.rpx
    ├── content/
    └── meta/
        └── iconTex.tga
```

### 6. Boot Raspberry Pi

1. Insert SD card into Raspberry Pi 4
2. Connect HDMI cable
3. Connect USB keyboard/gamepad
4. Connect power cable
5. CafeOS will boot → Select "Wii U Games"
6. Select and launch your game!

## 🎮 Usage

### Main Shell Navigation

- **Arrow Keys**: Navigate grid
- **Enter/Space**: Launch application
- **ESC**: Go back

### Wii U Game Launcher

1. Select "Wii U Games" from main shell
2. Game list is automatically scanned
3. Select game with arrow keys
4. Launch with Enter
5. Return to launcher with ESC

### Wii U Controls (In-Game)

```
WASD          → D-Pad
Arrow Keys    → Right Stick
Space         → A Button
Enter         → B Button
Q/E           → L/R Triggers
1/2           → -/+ Buttons
Tab           → Home Button
```

### Gamepad Support

Xbox, PlayStation and generic USB controllers are automatically detected and emulated as Wii U GamePad.

## 🧪 Testing on macOS (UTM)

Before deploying to Raspberry Pi, you can test the UI on macOS using UTM:

```bash
# See detailed instructions
cat UTM_TEST.md

# Quick test build
make utm-image
make utm-run
```

**Note:** Wii U emulation in UTM will be very slow. This is only for UI testing.

## 🛠️ Development

### Developing the Shell

Shell source code is in `src/shell/` directory. After making changes:

```bash
# Rebuild shell
cd src/shell
mkdir -p build && cd build
cmake ..
make

# Copy binary to Buildroot overlay
cp cafeos-shell ../../../buildroot/board/raspberrypi/overlay/opt/cafeos/
```

### Customizing Plymouth Splash

To customize logo and splash screen, see `boot/plymouth/themes/cafeos/README.md`.

### Adding New Applications

1. Place your application under `/opt/cafeos/apps/`
2. Add to `initializeDefaultApps()` function in `shellcontroller.cpp`
3. Rebuild the system

## 📦 Package Management

CafeOS is a minimal system. To add new packages:

```bash
# Select package in Buildroot menuconfig
make menuconfig

# Or manually add to defconfig
nano buildroot/configs/cafeos_rpi_defconfig

# Rebuild
make
```

## 🔧 Troubleshooting

### Won't Boot

1. Ensure SD card is written correctly
2. Check HDMI cable is connected
3. Check logs from serial console (UART)

### Shell Won't Open

```bash
# Connect via SSH (if network is working)
ssh root@cafeos.local

# Check service status
systemctl status cafeos-shell.service

# View logs
journalctl -u cafeos-shell.service -f
```

### Black Screen

1. Remove `quiet` parameter from `cmdline.txt`
2. Reboot to see kernel messages
3. Check DRM/EGLFS drivers

### Wii U Games Not Launching

```bash
# Check Cemu installation
/opt/cafeos/bin/cemu --version

# Test game manually
/opt/cafeos/bin/cemu -g /opt/cafeos/games/MyGame/code/MyGame.rpx

# Check logs
journalctl -u wiiu-launcher -f
```

## 🤝 Contributing

1. Fork the repository
2. Create feature branch (`git checkout -b feature/amazing-feature`)
3. Commit changes (`git commit -m 'Add amazing feature'`)
4. Push to branch (`git push origin feature/amazing-feature`)
5. Open Pull Request

## 📝 License

This project is licensed under the MIT License. See `LICENSE` file for details.

## 🙏 Acknowledgments

- [Cemu Team](https://cemu.info/) - Wii U emulator
- [Buildroot](https://buildroot.org/) - Embedded Linux build system
- [Qt Project](https://www.qt.io/) - Native UI framework
- [Raspberry Pi Foundation](https://www.raspberrypi.org/) - Amazing hardware
- [WiiUBrew Community](https://wiiubrew.org/) - Wii U homebrew documentation
- Nintendo - Wii U Cafe OS design inspiration

## 📞 Contact

For questions, please open an issue.

## ⚠️ Legal Disclaimer

This project is for **educational and research purposes only**.

- Only use games you **legally own**
- Dump games from your own console
- Do not use pirated content
- Respect Nintendo's copyrights

This project is not affiliated with or endorsed by Nintendo. Wii U and Cafe OS are trademarks of Nintendo.

---

**Made with ❤️ for the homebrew community**
