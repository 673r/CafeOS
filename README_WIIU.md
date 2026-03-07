# CafeOS - Wii U Emulation Edition

**Raspberry Pi 4 için Wii U oyunlarını çalıştırabilen özel Linux dağıtımı**

## 🎮 Ne Yapabilir?

CafeOS, gerçek Wii U Cafe OS'inden esinlenerek geliştirilmiş, **Wii U oyunlarını doğrudan çalıştırabilen** gömülü bir Linux sistemidir:

- ✅ **Wii U Oyunları**: RPX, WUD, WUX formatlarını destekler
- ✅ **Cemu Emülatör**: Optimize edilmiş Raspberry Pi 4 versiyonu
- ✅ **Native UI**: Wii U benzeri grid tabanlı launcher
- ✅ **GamePad Emülasyonu**: Klavye/gamepad/touchscreen desteği
- ✅ **DLC & Updates**: Ek içerik ve güncellemeler
- ✅ **Sessiz Boot**: Direkt oyun launcher'a açılır

## 🏗️ Mimari

```
┌─────────────────────────────────────┐
│   CafeOS Shell (Wii U Style UI)    │
│         ↓ Launch Game               │
├─────────────────────────────────────┤
│   Wii U Game Launcher (Qt6)        │
│         ↓ Select Game               │
├─────────────────────────────────────┤
│   Cemu Emulator (OpenGL)            │
│         ↓ Execute RPX               │
├─────────────────────────────────────┤
│   Mesa3D (V3D Driver)               │
│         ↓ GPU Rendering             │
├─────────────────────────────────────┤
│   Linux Kernel + EGLFS              │
│         ↓ Direct Hardware           │
├─────────────────────────────────────┤
│   Raspberry Pi 4 Hardware           │
└─────────────────────────────────────┘
```

## 🚀 Hızlı Başlangıç

### 1. Sistemi Derleyin

```bash
# Docker ortamını başlatın
make docker-build
make docker-up

# CafeOS'u derleyin (Cemu dahil)
make buildroot-config
make buildroot-build
```

### 2. SD Karta Yazın

```bash
# macOS'ta
diskutil list
diskutil unmountDisk /dev/diskX
sudo dd if=buildroot/output/images/sdcard.img of=/dev/rdiskX bs=4m
diskutil eject /dev/diskX
```

### 3. Oyunları Yükleyin

```bash
# SD kartı mount edin
# /opt/cafeos/games/ dizinine oyunları kopyalayın

# Örnek yapı:
/opt/cafeos/games/
├── SuperMarioMaker/
│   ├── code/
│   │   └── SuperMarioMaker.rpx
│   ├── content/
│   └── meta/
│       └── iconTex.tga
└── ZeldaBOTW/
    ├── code/
    └── content/
```

### 4. Raspberry Pi'de Çalıştırın

1. SD kartı takın
2. HDMI, klavye/gamepad bağlayın
3. Güç verin
4. CafeOS açılacak → "Wii U Games" seçin
5. Oyununuzu seçip başlatın!

## 🎯 Performans

### Raspberry Pi 4 (4GB/8GB)

**İyi Çalışan Oyunlar (50-60 FPS):**
- Super Mario Maker
- New Super Mario Bros. U
- Shovel Knight
- 2D platformer oyunlar

**Orta Performans (30-45 FPS):**
- Super Mario 3D World
- Donkey Kong Country
- Rayman Legends

**Düşük Performans (15-25 FPS):**
- Zelda: Breath of the Wild
- Xenoblade Chronicles X
- Ağır 3D oyunlar

### Optimizasyon İpuçları

```bash
# /boot/config.txt - Overclock
arm_freq=2000
over_voltage=6
gpu_freq=700
gpu_mem=512
```

## 📁 Proje Yapısı

```
CafeOS/
├── src/
│   ├── shell/              # Ana CafeOS shell
│   └── wiiu-launcher/      # Wii U oyun launcher
│       ├── gamemanager.cpp # Oyun tarama ve yönetim
│       ├── cemubackend.cpp # Cemu emülatör kontrolü
│       └── qml/main.qml    # Wii U tarzı UI
│
├── buildroot/
│   ├── package/cemu/       # Cemu Buildroot paketi
│   └── configs/            # Sistem yapılandırması
│
├── systemd/
│   ├── cafeos-shell.service
│   └── wiiu-launcher.service
│
└── docs/
    ├── WIIU_EMULATION.md   # Emülasyon rehberi
    └── ARCHITECTURE.md     # Sistem mimarisi
```

## 🎮 Kontroller

### Klavye (Varsayılan)

```
WASD          → D-Pad
Arrow Keys    → Right Stick
Space         → A Button
Enter         → B Button
Q/E           → L/R Triggers
1/2           → -/+ Buttons
Tab           → Home Button
```

### USB Gamepad

Xbox, PlayStation ve generic USB controller'lar otomatik algılanır.

### Wii U GamePad Emülasyonu

- Touchscreen: Fare veya USB touchscreen
- Gyro: USB IMU (MPU6050) veya klavye simülasyonu
- NFC: USB NFC okuyucu (ACR122U)

## 🔧 Gelişmiş Kullanım

### SSH Erişimi

```bash
ssh root@cafeos.local
# Şifre yok (varsayılan)
```

### Oyun Ekleme (Network)

```bash
scp MyGame.wud root@cafeos.local:/opt/cafeos/games/
```

### Cemu Ayarları

```bash
# Manuel Cemu başlatma
/opt/cafeos/bin/cemu -g /opt/cafeos/games/MyGame/code/MyGame.rpx

# Grafik API değiştirme
/opt/cafeos/bin/cemu --graphics-api OpenGL

# Debug mode
QT_LOGGING_RULES="*.debug=true" /opt/cafeos/bin/cemu -g game.rpx
```

### Log İnceleme

```bash
# Shell logs
journalctl -u cafeos-shell.service -f

# Launcher logs
journalctl -u wiiu-launcher.service -f

# Cemu logs
tail -f /opt/cafeos/cemu/log.txt
```

## 🔐 Yasal Uyarı

⚠️ **ÖNEMLİ**: 

Bu proje **eğitim amaçlıdır**. Wii U oyunlarını kullanmak için:

1. Oyunun **orijinal kopyasına sahip** olmalısınız
2. Oyun dump'ları **kendi konsolunuzdan** alınmalı
3. **Korsan içerik kullanmayın**
4. Nintendo'nun telif haklarına saygı gösterin

## 📚 Dokümantasyon

- **README.md**: Genel sistem bilgisi
- **QUICKSTART.md**: Hızlı başlangıç
- **docs/WIIU_EMULATION.md**: Detaylı emülasyon rehberi
- **docs/ARCHITECTURE.md**: Sistem mimarisi
- **docs/DEVELOPMENT.md**: Geliştirme rehberi

## 🤝 Katkıda Bulunma

1. Fork yapın
2. Feature branch oluşturun
3. Commit yapın
4. Pull request açın

## 🙏 Teşekkürler

- [Cemu Team](https://cemu.info/) - Wii U emülatörü
- [Buildroot](https://buildroot.org/) - Gömülü Linux
- [Qt Project](https://www.qt.io/) - UI framework
- [WiiUBrew](https://wiiubrew.org/) - Wii U homebrew community

## 📄 Lisans

MIT License - Detaylar için `LICENSE` dosyasına bakın.

---

**Not**: Bu proje Nintendo ile bağlantılı değildir. Wii U ve Cafe OS, Nintendo'nun ticari markalarıdır.
