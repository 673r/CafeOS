# CafeOS Testing Checklist

Use this checklist to verify your CafeOS build before deploying to Raspberry Pi.

## 🏗️ Build Phase

### Docker Environment
- [ ] Docker Desktop installed and running
- [ ] `docker-compose up -d` successful
- [ ] Container accessible via `docker-compose exec cafeos-builder bash`
- [ ] Buildroot directory exists at `/home/builder/buildroot`

### Buildroot Configuration
- [ ] `make cafeos_rpi_defconfig` loads without errors
- [ ] Qt6 packages enabled in config
- [ ] Mesa3D and EGLFS enabled
- [ ] Cemu package configured
- [ ] External tree properly linked

### Compilation
- [ ] `make` completes without errors
- [ ] Build time: 2-4 hours (first time)
- [ ] Output directory created: `output/images/`
- [ ] `sdcard.img` file exists
- [ ] Image size: ~500MB-1GB

## 💾 Image Phase

### SD Card Preparation
- [ ] SD card is 8GB or larger
- [ ] SD card properly unmounted before writing
- [ ] `dd` command completes successfully
- [ ] No write errors reported
- [ ] SD card ejected safely

### Image Verification
- [ ] Boot partition visible (FAT32)
- [ ] Root partition visible (ext4)
- [ ] `config.txt` exists in boot partition
- [ ] `cmdline.txt` exists in boot partition
- [ ] Kernel image present (`zImage`)

## 🎮 Wii U Games Setup

### Game Files
- [ ] Games copied to `/opt/cafeos/games/`
- [ ] Proper directory structure (code/content/meta)
- [ ] `.rpx` files present
- [ ] Icon files exist (`iconTex.tga`)
- [ ] File permissions correct (readable)

### Game Formats
- [ ] RPX files tested
- [ ] WUD files tested (if using)
- [ ] WUX files tested (if using)
- [ ] DLC structure correct
- [ ] Update structure correct

## 🖥️ UTM Testing (Optional)

### VM Setup
- [ ] UTM installed on macOS
- [ ] VM created with ARM64/x86_64
- [ ] 4GB RAM allocated
- [ ] Image imported successfully
- [ ] Network configured

### UI Testing
- [ ] Shell launches
- [ ] Grid navigation works
- [ ] Applications visible
- [ ] Wii U Games app present
- [ ] Keyboard input responsive

### Game Launcher
- [ ] Launcher opens
- [ ] Games scanned automatically
- [ ] Game list displays
- [ ] Game metadata shows
- [ ] Selection works

## 🥧 Raspberry Pi Testing

### First Boot
- [ ] Power LED lights up
- [ ] HDMI output detected
- [ ] Plymouth splash shows
- [ ] No kernel panic
- [ ] Boot completes in <60 seconds

### Shell Verification
- [ ] CafeOS shell appears
- [ ] Grid layout visible
- [ ] Icons render correctly
- [ ] Time displays correctly
- [ ] Navigation responsive

### Input Devices
- [ ] USB keyboard detected
- [ ] Arrow keys work
- [ ] Enter/Space work
- [ ] USB gamepad detected
- [ ] Gamepad buttons mapped

### Wii U Launcher
- [ ] "Wii U Games" app launches
- [ ] Game scanning works
- [ ] Games display in grid
- [ ] Game selection works
- [ ] Can return to shell

### Cemu Emulation
- [ ] Cemu binary exists
- [ ] Cemu version displays
- [ ] Game launches
- [ ] Graphics render
- [ ] Audio works (if enabled)
- [ ] Controls responsive
- [ ] FPS acceptable

## 🌐 Network Testing

### Connectivity
- [ ] Ethernet detected
- [ ] IP address assigned
- [ ] Can ping gateway
- [ ] Internet accessible
- [ ] SSH enabled

### SSH Access
- [ ] Can SSH to `root@cafeos.local`
- [ ] No password required (default)
- [ ] Shell access works
- [ ] Can view logs
- [ ] File transfer works

## 🔧 System Services

### Systemd Services
- [ ] `cafeos-shell.service` active
- [ ] `wiiu-launcher.service` available
- [ ] No failed services
- [ ] Logs accessible
- [ ] Auto-restart works

### Performance
- [ ] CPU usage normal (<50% idle)
- [ ] Memory usage acceptable
- [ ] GPU memory allocated (256MB+)
- [ ] No thermal throttling
- [ ] Storage not full

## 🎯 Game Performance

### 2D Games
- [ ] 50-60 FPS achieved
- [ ] No stuttering
- [ ] Controls lag-free
- [ ] Graphics correct
- [ ] Audio synced

### 3D Games
- [ ] 20-45 FPS achieved
- [ ] Playable performance
- [ ] No crashes
- [ ] Shader cache builds
- [ ] Saves work

## 🐛 Known Issues Check

### Expected Behaviors
- [ ] First game launch slow (shader compile)
- [ ] Subsequent launches faster
- [ ] Some games may not work
- [ ] Heavy 3D games slow
- [ ] Cemu logs warnings (normal)

### Critical Issues
- [ ] No black screen on boot
- [ ] No kernel panic
- [ ] No filesystem corruption
- [ ] No infinite boot loop
- [ ] No complete system freeze

## 📊 Performance Benchmarks

### Shell Performance
- Boot time: _____ seconds
- Shell response: _____ ms
- Grid scroll: _____ FPS
- App launch time: _____ seconds

### Emulation Performance
- 2D game FPS: _____
- 3D game FPS: _____
- Shader compile time: _____ seconds
- Load time: _____ seconds

## ✅ Final Verification

- [ ] All critical tests passed
- [ ] Performance acceptable
- [ ] No major bugs found
- [ ] Documentation reviewed
- [ ] Ready for use

## 📝 Notes

**Issues Found:**
```
[Write any issues or observations here]
```

**Performance Notes:**
```
[Write performance observations here]
```

**Games Tested:**
```
[List games tested and their status]
```

---

**Test Date:** ___________
**Tester:** ___________
**Build Version:** ___________
**Hardware:** Raspberry Pi 4 (___GB RAM)
