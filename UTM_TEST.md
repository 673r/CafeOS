# Testing CafeOS on macOS with UTM

This guide explains how to test CafeOS on your Mac using UTM (Virtual Machine) before deploying to Raspberry Pi.

## 🖥️ Requirements

- macOS (Apple Silicon M1/M2/M3 or Intel)
- [UTM](https://mac.getutm.app/) installed
- At least 8GB RAM available
- 20GB free disk space

## 📦 Quick Test Setup

### Option 1: QEMU ARM64 Emulation (Recommended for Testing)

```bash
# Build for QEMU instead of Raspberry Pi
cd /path/to/CafeOS

# Create QEMU config
cp buildroot/configs/cafeos_rpi_defconfig buildroot/configs/cafeos_qemu_defconfig

# Edit for QEMU ARM64
# Change BR2_arm to BR2_aarch64
# Change BR2_cortex_a72 to BR2_cortex_a57
```

### Option 2: x86_64 Build for Faster Testing

For quick UI testing without Raspberry Pi hardware:

```bash
# Use x86_64 architecture
make docker-shell

# Inside container
cd /home/builder/buildroot
make qemu_x86_64_defconfig

# Add Qt6 and our packages
make menuconfig
# Enable: Qt6, Mesa3D, EGLFS

# Build
make -j$(nproc)
```

## 🚀 Running in UTM

### 1. Create New VM

1. Open UTM
2. Click "Create a New Virtual Machine"
3. Select "Emulate"
4. Choose "Linux"

### 2. Configure VM

**System:**
- Architecture: ARM64 (aarch64) or x86_64
- RAM: 4096 MB minimum
- CPU Cores: 4

**Drives:**
- Import the built `sdcard.img` or `rootfs.ext4`
- Or create new drive and extract rootfs

**Display:**
- Emulated Display Card: virtio-gpu-pci
- Resolution: 1920x1080

**Network:**
- Shared Network (for SSH access)

### 3. Boot Configuration

Create a startup script for UTM:

```bash
#!/bin/bash
# utm-boot.sh

# Set Qt platform
export QT_QPA_PLATFORM=linuxfb
export QT_QPA_FB_DRM=1

# Start CafeOS Shell
/opt/cafeos/cafeos-shell
```

## 🎮 Testing Wii U Emulation

**Note:** Cemu emulation in UTM will be **very slow** due to nested virtualization. This is only for UI testing.

### Test Game Launcher UI

```bash
# SSH into VM
ssh root@localhost -p 2222

# Test launcher without Cemu
QT_QPA_PLATFORM=linuxfb /opt/cafeos/bin/wiiu-launcher
```

### Mock Game Data

Create fake game entries for UI testing:

```bash
mkdir -p /opt/cafeos/games/TestGame/code
mkdir -p /opt/cafeos/games/TestGame/meta

# Create dummy RPX
touch /opt/cafeos/games/TestGame/code/TestGame.rpx

# Create meta.xml
cat > /opt/cafeos/games/TestGame/meta/meta.xml << 'EOF'
<?xml version="1.0" encoding="utf-8"?>
<menu>
  <title_name>Test Game</title_name>
  <publisher>Test Publisher</publisher>
  <region>USA</region>
</menu>
EOF
```

## 🔧 Development Workflow

### 1. Build on macOS

```bash
# Build shell locally for testing
cd src/shell
mkdir build && cd build
cmake ..
make

# Test on macOS (will use Cocoa, not EGLFS)
./cafeos-shell
```

### 2. Deploy to UTM

```bash
# Copy to VM
scp cafeos-shell root@localhost:/opt/cafeos/

# Restart service in VM
ssh root@localhost
systemctl restart cafeos-shell
```

### 3. Live Development

Use shared folder between macOS and UTM:

1. UTM → Settings → Sharing
2. Enable "Share Directory"
3. Mount in VM: `/media/shared`

## 📊 Performance Expectations

### UTM Performance (Emulation)

| Component | Performance | Notes |
|-----------|-------------|-------|
| Shell UI | Good | Qt renders well |
| 2D Graphics | Good | Simple animations work |
| Cemu Emulation | Very Slow | Not practical for gaming |
| Network | Good | SSH and file transfer |

### Real Raspberry Pi 4 Performance

| Component | Performance | Notes |
|-----------|-------------|-------|
| Shell UI | Excellent | Native hardware |
| 2D Games | 60 FPS | Full speed |
| 3D Games | 20-45 FPS | Playable |
| Cemu | Optimized | Direct GPU access |

## 🐛 Troubleshooting

### Black Screen

```bash
# Check if shell is running
ps aux | grep cafeos-shell

# Check logs
journalctl -u cafeos-shell -f

# Try framebuffer
export QT_QPA_PLATFORM=linuxfb
/opt/cafeos/cafeos-shell
```

### No Display Output

```bash
# Check DRM devices
ls -la /dev/dri/

# Test with fbdev
cat /dev/urandom > /dev/fb0
```

### Keyboard Not Working

```bash
# Check input devices
ls -la /dev/input/

# Test with evtest
evtest /dev/input/event0
```

## 💡 Tips

1. **Use x86_64 for UI development** - Much faster than ARM emulation
2. **Test on real hardware** - Cemu needs native performance
3. **Shared folders** - Quick file transfer for development
4. **SSH access** - Remote debugging and log viewing
5. **Snapshots** - Save VM state before testing changes

## 🎯 What to Test in UTM

✅ **Good for Testing:**
- Shell UI and navigation
- Game launcher UI
- Game scanning and metadata
- Controller input mapping
- Network connectivity
- System services

❌ **Not Suitable:**
- Actual Wii U game emulation
- Performance benchmarks
- GPU-intensive operations
- Real-time gaming

## 🚀 Next Steps

After testing in UTM:

1. ✅ Verify UI works correctly
2. ✅ Test navigation and controls
3. ✅ Check game scanning
4. 🎯 Deploy to real Raspberry Pi 4
5. 🎮 Test actual Wii U games

---

**Remember:** UTM is for development and UI testing only. Real Wii U emulation requires native Raspberry Pi 4 hardware!
