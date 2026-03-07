# CafeOS Geliştirme Rehberi

## Geliştirme Ortamı Kurulumu

### Shell Geliştirme (macOS)

```bash
# Qt6 kurulumu
brew install qt@6

# CMake ve build tools
brew install cmake ninja

# Proje dizinine gidin
cd src/shell

# Build
mkdir build && cd build
cmake ..
make -j$(sysctl -n hw.ncpu)

# Test (macOS'ta EGLFS çalışmaz, test için xcb kullanın)
QT_QPA_PLATFORM=cocoa ./cafeos-shell
```

### Buildroot Geliştirme

```bash
# Docker container'da
docker-compose exec cafeos-builder bash

# Menuconfig ile paket ekleme
cd /home/builder/buildroot
make menuconfig

# Defconfig'i kaydet
make savedefconfig BR2_DEFCONFIG=/home/builder/cafeos-external/configs/cafeos_rpi_defconfig
```

## Shell Özelleştirme

### Yeni Uygulama Ekleme

`src/shell/shellcontroller.cpp` dosyasını düzenleyin:

```cpp
void ShellController::initializeDefaultApps()
{
    m_appModel.addApp({
        "myapp",                    // Benzersiz ID
        "My App",                   // Görünen isim
        "🎨",                       // Icon (emoji veya path)
        "/opt/cafeos/apps/myapp",  // Çalıştırılabilir dosya
        false                       // Başlangıç durumu
    });
}
```

### QML Arayüzü Değiştirme

`src/shell/qml/main.qml` dosyasında:

```qml
// Arka plan rengini değiştir
color: "#d0d0d0"  // Wii U gri

// Grid boyutunu ayarla
cellWidth: 280
cellHeight: 280

// Animasyon süresini değiştir
NumberAnimation { duration: 200 }
```

### Gamepad Desteği Ekleme

```cpp
// shellcontroller.h'a ekleyin
#include <QGamepad>

class ShellController : public QObject
{
    Q_OBJECT
private:
    QGamepad *m_gamepad;
    
private slots:
    void onGamepadButtonPressed(int button);
};
```

## Buildroot Paket Ekleme

### Örnek: Python Paketi

```bash
# menuconfig'de
Target packages → Interpreter languages and scripting → python3

# Veya defconfig'e ekleyin
BR2_PACKAGE_PYTHON3=y
```

### Özel Paket Oluşturma

`buildroot/package/mypackage/` dizini oluşturun:

```makefile
# mypackage.mk
MYPACKAGE_VERSION = 1.0.0
MYPACKAGE_SOURCE = mypackage-$(MYPACKAGE_VERSION).tar.gz
MYPACKAGE_SITE = http://example.com/downloads

define MYPACKAGE_BUILD_CMDS
    $(MAKE) -C $(@D)
endef

define MYPACKAGE_INSTALL_TARGET_CMDS
    $(INSTALL) -D -m 0755 $(@D)/myapp $(TARGET_DIR)/opt/cafeos/apps/myapp
endef

$(eval $(generic-package))
```

## Debugging

### Serial Console Debugging

```bash
# /boot/cmdline.txt'den 'quiet' parametresini kaldırın
console=serial0,115200 console=tty3 root=/dev/mmcblk0p2 rootfstype=ext4

# macOS'ta serial bağlantı
screen /dev/tty.usbserial-* 115200
```

### SSH ile Bağlanma

```bash
# Raspberry Pi'nin IP'sini bulun
# Router'dan veya:
nmap -sn 192.168.1.0/24

# SSH bağlantısı
ssh root@<IP_ADDRESS>

# Logları görüntüle
journalctl -u cafeos-shell.service -f
```

### Qt Debug Çıktısı

```bash
# Shell servisini debug mode'da çalıştır
systemctl stop cafeos-shell
QT_LOGGING_RULES="*.debug=true" /opt/cafeos/cafeos-shell
```

## Test Etme

### Birim Testleri (Gelecek)

```cpp
// tests/test_shellcontroller.cpp
#include <QtTest/QtTest>
#include "shellcontroller.h"

class TestShellController : public QObject
{
    Q_OBJECT
private slots:
    void testAppModel();
    void testNavigation();
};
```

### Integration Test

```bash
# Playwright ile UI testi (gelecek özellik)
# Screenshot karşılaştırma
# Otomatik navigasyon testi
```

## Performans Profiling

### Qt QML Profiler

```bash
# QML profiling aktif
QSG_RENDER_TIMING=1 /opt/cafeos/cafeos-shell
```

### System Profiling

```bash
# CPU kullanımı
top -b -n 1

# Memory kullanımı
free -h

# GPU memory
vcgencmd get_mem gpu
```

## Dağıtım

### Release Build

```bash
# Optimizasyonlu derleme
make buildroot-build

# Image boyutunu küçült
make BR2_JLEVEL=$(nproc) BR2_OPTIMIZE_2=y
```

### OTA Update (Gelecek)

```bash
# Dual partition sistemi
# A/B partition şeması
# Atomic updates
```

## Katkıda Bulunma

1. Fork yapın
2. Feature branch oluşturun
3. Testleri yazın
4. Commit yapın (conventional commits)
5. Pull request açın

### Commit Mesaj Formatı

```
feat: Yeni özellik ekle
fix: Bug düzelt
docs: Dokümantasyon güncelle
style: Kod formatı
refactor: Kod yeniden yapılandırma
test: Test ekle
chore: Build/config değişikliği
```
