# CafeOS UTM Quick Start Guide

**Test CafeOS on your Mac with UTM in 3 steps!**

## 🎯 What You'll Get

A bootable ISO image that runs CafeOS in UTM virtual machine on your Mac. Perfect for testing the UI before deploying to Raspberry Pi.

## ⚡ Quick Steps

### 1. Build the ISO

```bash
cd /Users/mustafacillioglu/Documents/GitHub/CafeOS

# Start Docker (if not already running)
make docker-up

# Build bootable ISO (takes 1-2 hours)
make utm-iso
```

**Output:** `buildroot/output/images/rootfs.iso9660`

### 2. Create UTM Virtual Machine

1. **Open UTM** on your Mac
2. Click **"+"** → **"Create a New Virtual Machine"**
3. Select **"Virtualize"** (faster) or **"Emulate"**
4. Choose **"Other"**

### 3. Configure VM

**Boot:**
- Boot Device: **CD/DVD Image**
- Path: Browse to `buildroot/output/images/rootfs.iso9660`
- ✅ Enable **UEFI Boot**

**System:**
- Architecture: **x86_64**
- Memory: **4096 MB** (4GB)
- CPU Cores: **4**

**Display:**
- Emulated Display: **virtio-gpu-pci**
- Resolution: **1920x1080**

**Network:**
- Network Mode: **Shared Network**

### 4. Boot and Test!

1. Click **▶️ Play** to start VM
2. CafeOS will boot (may take 30-60 seconds)
3. Shell should appear automatically
4. Test navigation with arrow keys
5. Launch "Wii U Games" to see game launcher

## 🎮 What Works in UTM

✅ **Fully Functional:**
- CafeOS Shell UI
- Grid navigation
- Game launcher interface
- Game scanning (with mock data)
- Keyboard input
- Network connectivity
- SSH access

⚠️ **Limited:**
- Cemu emulation (very slow)
- 3D graphics (software rendering)
- Actual game playing (not practical)

## 🔧 Troubleshooting

### ISO Build Fails

```bash
# Clean and retry
make clean
make utm-iso
```

### Black Screen on Boot

- Ensure UEFI Boot is enabled in UTM
- Try changing display to "Console Only"
- Check VM logs in UTM

### Can't Find ISO File

```bash
# Check if file exists
ls -lh buildroot/output/images/rootfs.iso9660

# If missing, rebuild
make utm-iso
```

### Keyboard Not Working

- Click inside VM window to capture input
- Try USB keyboard passthrough in UTM settings

## 📊 Performance

**UTM (x86_64 virtualization):**
- Boot time: ~30-60 seconds
- Shell UI: Smooth
- Navigation: Responsive
- Cemu: Very slow (not for gaming)

**Real Raspberry Pi 4:**
- Boot time: ~20-30 seconds
- Shell UI: Native speed
- Cemu: Full performance
- Games: Playable

## 🧪 Testing Workflow

### 1. Test Shell UI

```bash
# Inside VM, check if shell is running
ps aux | grep cafeos-shell

# View logs
journalctl -u cafeos-shell -f
```

### 2. Test Game Launcher

1. Navigate to "Wii U Games" in shell
2. Launcher should open
3. Create mock game data (see below)
4. Test game scanning

### 3. Create Mock Games

SSH into VM (if network is configured):

```bash
# From your Mac
ssh root@localhost -p 2222

# Inside VM
mkdir -p /opt/cafeos/games/TestGame/code
mkdir -p /opt/cafeos/games/TestGame/meta

touch /opt/cafeos/games/TestGame/code/TestGame.rpx

cat > /opt/cafeos/games/TestGame/meta/meta.xml << 'EOF'
<?xml version="1.0" encoding="utf-8"?>
<menu>
  <title_name>Test Game</title_name>
  <publisher>Test Publisher</publisher>
  <region>USA</region>
</menu>
EOF

# Refresh game list
systemctl restart wiiu-launcher
```

## 🚀 Next Steps

After testing in UTM:

1. ✅ Verify UI works
2. ✅ Test all navigation
3. ✅ Check game scanning
4. 🎯 **Deploy to Raspberry Pi 4** for real gaming
5. 🎮 Test actual Wii U games

## 💡 Tips

- **Snapshots**: Save VM state before testing changes
- **Shared Folders**: Share files between Mac and VM
- **SSH**: Enable for remote access and debugging
- **Console Mode**: Use for better performance
- **Real Hardware**: UTM is for testing only, use RPi4 for gaming

## 📝 Build Times

| Task | Time | Notes |
|------|------|-------|
| First ISO build | 1-2 hours | Downloads packages |
| Subsequent builds | 30-60 min | Incremental |
| Boot in UTM | 30-60 sec | First boot |
| Shell launch | 5-10 sec | After boot |

## ⚠️ Important Notes

1. **UTM is for UI testing only** - Cemu will be too slow for actual gaming
2. **Use Raspberry Pi 4** for real Wii U game emulation
3. **x86_64 ISO** is different from ARM RPi image
4. **Network may need configuration** for SSH access
5. **UEFI boot required** - Enable in UTM settings

---

**Ready to build?**

```bash
make utm-iso
```

Then open UTM and import the ISO! 🚀
