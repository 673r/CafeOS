# CafeOS Mimari Dokümantasyonu

## Sistem Mimarisi

CafeOS, katmanlı bir mimari kullanarak doğrudan donanım üzerinde çalışan gömülü bir Linux dağıtımıdır.

```
┌─────────────────────────────────────────────┐
│         CafeOS Native Shell (Qt6)           │
│    (Wii U tarzı grid tabanlı arayüz)        │
└─────────────────────────────────────────────┘
                    ↓
┌─────────────────────────────────────────────┐
│         EGLFS (Qt Platform Plugin)          │
│    (Doğrudan framebuffer rendering)         │
└─────────────────────────────────────────────┘
                    ↓
┌─────────────────────────────────────────────┐
│      Mesa3D + DRM/KMS (Graphics Stack)      │
│    (VC4/V3D Gallium sürücüleri)             │
└─────────────────────────────────────────────┘
                    ↓
┌─────────────────────────────────────────────┐
│         Linux Kernel (5.15+)                │
│    (Raspberry Pi 4 optimizasyonlu)          │
└─────────────────────────────────────────────┘
                    ↓
┌─────────────────────────────────────────────┐
│         Raspberry Pi 4 Hardware             │
│    (BCM2711 SoC, VideoCore VI GPU)          │
└─────────────────────────────────────────────┘
```

## Bileşen Detayları

### 1. Bootloader Katmanı

**Raspberry Pi Firmware**
- `bootcode.bin`: İlk aşama bootloader
- `start4.elf`: GPU firmware
- `config.txt`: Donanım yapılandırması
- `cmdline.txt`: Kernel parametreleri (silent boot)

**Boot Süreci:**
1. GPU başlar ve firmware yükler
2. `config.txt` okunur (GPU memory, overlays)
3. Kernel yüklenir (`zImage`)
4. Plymouth splash gösterilir
5. Systemd init başlar
6. CafeOS Shell otomatik açılır

### 2. Kernel Katmanı

**Özellikler:**
- BCM2711 (Cortex-A72) desteği
- VC4/V3D DRM sürücüleri
- KMS (Kernel Mode Setting)
- Device Tree overlays
- Silent boot (loglevel=0, quiet)

**Kernel Parametreleri:**
```
console=serial0,115200 console=tty3 
root=/dev/mmcblk0p2 rootfstype=ext4 
rootwait quiet splash loglevel=0 
logo.nologo vt.global_cursor_default=0 
plymouth.ignore-serial-consoles
```

### 3. Graphics Stack

**Mesa3D:**
- Gallium VC4 sürücüsü (RPi 0-3)
- Gallium V3D sürücüsü (RPi 4)
- OpenGL ES 2.0/3.0 desteği
- EGL implementasyonu

**DRM/KMS:**
- Direct Rendering Manager
- Kernel Mode Setting
- `/dev/dri/card1` device
- HDMI output yönetimi

**EGLFS:**
- Qt'nin EGL fullscreen platform plugin'i
- X11/Wayland gerektirmez
- Doğrudan framebuffer erişimi
- KMS backend kullanır

### 4. Init Sistemi (systemd)

**Servis Hiyerarşisi:**
```
multi-user.target
    ├── plymouth-quit.service
    ├── systemd-user-sessions.service
    └── cafeos-shell.service (WantedBy)
            ├── After: plymouth-quit
            ├── Conflicts: getty@tty1
            └── Restart: always
```

**Otomatik Başlatma:**
- Getty servisleri devre dışı
- Autologin yapılandırması (backup)
- Shell doğrudan root olarak çalışır
- Çökme durumunda otomatik restart

### 5. CafeOS Shell

**Teknoloji Stack:**
- **Dil**: C++17
- **Framework**: Qt 6.x
- **UI**: QML (Qt Quick)
- **Platform**: EGLFS (no X11/Wayland)
- **Build**: CMake

**Mimari:**

```cpp
main.cpp
    └── QGuiApplication
        └── QQmlApplicationEngine
            ├── ShellController (C++ backend)
            │   ├── AppListModel
            │   │   └── AppItem[]
            │   ├── Time management
            │   ├── Input handling
            │   └── Process management
            └── main.qml (QML frontend)
                ├── ApplicationWindow
                ├── GridView (app tiles)
                ├── Top bar (logo, time)
                └── Bottom bar (hints)
```

**Özellikler:**
- Grid tabanlı uygulama başlatıcı
- Keyboard/gamepad navigasyonu
- Gerçek zamanlı saat gösterimi
- Uygulama durum takibi
- Sistem güç yönetimi

### 6. Filesystem Yapısı

```
/
├── boot/                    # Boot partition (FAT32)
│   ├── bootcode.bin
│   ├── start4.elf
│   ├── config.txt
│   ├── cmdline.txt
│   ├── zImage
│   └── bcm2711-rpi-4-b.dtb
│
├── opt/cafeos/              # CafeOS uygulamaları
│   ├── cafeos-shell         # Ana shell binary
│   ├── kmsconfig.json       # EGLFS KMS config
│   └── apps/                # Kullanıcı uygulamaları
│
├── etc/
│   ├── systemd/system/
│   │   └── cafeos-shell.service
│   └── profile.d/
│       └── qt-eglfs.sh      # Qt environment
│
└── usr/share/plymouth/
    └── themes/cafeos/       # Boot splash
```

## Veri Akışı

### Uygulama Başlatma

```
User Input (Keyboard/Gamepad)
    ↓
QML Event Handler (Keys.onPressed)
    ↓
ShellController::launchApp(index)
    ↓
QProcess::start(execPath)
    ↓
AppListModel::updateAppStatus(running=true)
    ↓
QML UI Update (running indicator)
```

### Grafik Rendering

```
QML Scene Graph
    ↓
Qt Quick Renderer
    ↓
OpenGL ES calls
    ↓
Mesa3D (V3D driver)
    ↓
DRM/KMS (kernel)
    ↓
VideoCore VI GPU
    ↓
HDMI Output
```

## Performans Optimizasyonları

### Boot Hızı
- Minimal kernel modülleri
- Plymouth ile paralel başlatma
- Gereksiz servisler devre dışı
- Autologin bypass

### Runtime Performans
- EGLFS doğrudan rendering (no compositor)
- GPU memory: 256MB
- CPU overclock: 1.8GHz
- Qt Quick Scene Graph optimizasyonları

### Bellek Kullanımı
- Minimal rootfs (~512MB)
- Sadece gerekli kütüphaneler
- Shared libraries
- On-demand uygulama yükleme

## Güvenlik Notları

⚠️ **Üretim Ortamı İçin:**

1. Root otomatik login'i kaldırın
2. SSH şifre koruması ekleyin
3. Firewall yapılandırın
4. Gereksiz servisleri kapatın
5. Kernel hardening parametreleri

## Genişletme Noktaları

### Yeni Uygulama Ekleme

```cpp
// shellcontroller.cpp
m_appModel.addApp({
    "myapp",              // ID
    "My Application",     // Name
    "🎨",                 // Icon (emoji)
    "/opt/cafeos/apps/myapp",  // Exec path
    false                 // Running status
});
```

### Özel Kernel Modülü

```makefile
# buildroot/configs/cafeos_rpi_defconfig
BR2_PACKAGE_MY_DRIVER=y
```

### Plymouth Teması

`boot/plymouth/themes/cafeos/` altında yeni görseller ekleyin.

## Debugging

### Serial Console

```bash
# /boot/config.txt
enable_uart=1

# macOS'ta
screen /dev/tty.usbserial-* 115200
```

### SSH Access

```bash
# Buildroot'ta dropbear aktif
ssh root@cafeos.local
```

### Systemd Logs

```bash
journalctl -u cafeos-shell.service -f
```

### Qt Debug

```bash
# Environment variable
export QT_LOGGING_RULES="*.debug=true"
```

## Referanslar

- [Buildroot Manual](https://buildroot.org/downloads/manual/manual.html)
- [Qt EGLFS Platform](https://doc.qt.io/qt-6/embedded-linux.html)
- [Raspberry Pi Documentation](https://www.raspberrypi.com/documentation/)
- [Mesa3D V3D Driver](https://docs.mesa3d.org/drivers/v3d.html)
