# Wii U Emülasyon Rehberi

CafeOS, Cemu emülatörü kullanarak Wii U oyunlarını Raspberry Pi 4 üzerinde çalıştırabilir.

## 🎮 Desteklenen Formatlar

- **RPX**: Wii U executable (homebrew)
- **WUD**: Wii U Disc Image (tam oyun dump'ı)
- **WUX**: Compressed WUD (sıkıştırılmış)
- **Loadiine**: Klasör formatında oyunlar

## 📁 Oyun Kurulumu

### 1. Oyun Dosyalarını Kopyalayın

```bash
# USB veya SD kart üzerinden
mkdir -p /opt/cafeos/games
cp /media/usb/MyGame.wud /opt/cafeos/games/

# Veya ağ üzerinden
scp MyGame.wud root@cafeos.local:/opt/cafeos/games/
```

### 2. Oyun Yapısı

Wii U oyunları genellikle şu yapıdadır:

```
/opt/cafeos/games/
└── MyGame/
    ├── code/
    │   └── MyGame.rpx          # Ana executable
    ├── content/
    │   ├── Common/             # Ortak dosyalar
    │   └── 0010/               # Bölge-specific
    └── meta/
        ├── iconTex.tga         # Oyun ikonu
        ├── bootLogoTex.tga     # Boot logosu
        └── meta.xml            # Metadata
```

### 3. DLC ve Update'ler

```
/opt/cafeos/games/
├── MyGame/                     # Base game
├── MyGame_DLC/                 # DLC content
│   └── aoc/
└── MyGame_Update/              # Update patch
    └── code/
```

## 🎯 Cemu Yapılandırması

### Grafik Ayarları

CafeOS otomatik olarak şu ayarları kullanır:

- **API**: OpenGL (Raspberry Pi için optimize)
- **Çözünürlük**: 1920x1080 (native)
- **VSync**: Açık
- **Shader Cache**: Aktif

### Controller Mapping

Wii U GamePad emülasyonu için:

```bash
# Klavye mapping (varsayılan)
WASD: D-Pad
Arrow Keys: Right Stick
Space: A Button
Enter: B Button
Q/E: L/R Triggers

# USB Gamepad (otomatik algılanır)
Xbox/PlayStation controller'lar desteklenir
```

### Performans İpuçları

**Raspberry Pi 4 için öneriler:**

1. **Overclock** (opsiyonel):
```bash
# /boot/config.txt
arm_freq=2000
over_voltage=6
gpu_freq=700
```

2. **Düşük çözünürlük oyunlar**:
   - 2D oyunlar: 60 FPS
   - 3D oyunlar: 20-30 FPS (beklenen)

3. **Shader cache**:
   - İlk çalıştırmada yavaş (shader derleme)
   - Sonraki çalıştırmalarda hızlı

## 🔧 Sorun Giderme

### Oyun Başlamıyor

```bash
# Cemu loglarını kontrol edin
journalctl -u wiiu-launcher -f

# Manuel test
/opt/cafeos/bin/cemu -g /opt/cafeos/games/MyGame/code/MyGame.rpx
```

### Düşük FPS

```bash
# GPU memory artırın
# /boot/config.txt
gpu_mem=512

# Reboot
reboot
```

### Controller Çalışmıyor

```bash
# Input cihazlarını kontrol edin
ls -la /dev/input/

# evtest ile test edin
evtest /dev/input/event0
```

### Grafik Hataları

```bash
# Mesa debug
export MESA_DEBUG=1
export LIBGL_DEBUG=verbose

# Cemu'yu manuel başlatın
/opt/cafeos/bin/cemu -g /path/to/game.rpx
```

## 📊 Performans Beklentileri

### Raspberry Pi 4 (4GB/8GB)

| Oyun Türü | Beklenen FPS | Oynanabilirlik |
|-----------|--------------|----------------|
| 2D Platformer | 50-60 | Mükemmel |
| Hafif 3D | 30-45 | İyi |
| Ağır 3D | 15-25 | Orta |
| AAA Oyunlar | 10-20 | Zor |

### Önerilen Oyunlar

**İyi Çalışanlar:**
- Super Mario Maker
- New Super Mario Bros. U
- Shovel Knight
- Shantae series
- Indie games

**Orta Performans:**
- Super Mario 3D World
- Donkey Kong Country: Tropical Freeze
- Rayman Legends

**Zor:**
- The Legend of Zelda: Breath of the Wild
- Xenoblade Chronicles X
- Bayonetta 2

## 🎮 Wii U GamePad Emülasyonu

CafeOS, Wii U GamePad'i şu şekilde emüle eder:

### Touchscreen

- **Fare**: Touchscreen olarak kullanılır
- **Dokunmatik ekran**: USB touchscreen desteklenir

### Gyro/Accelerometer

- **USB IMU**: MPU6050 gibi sensörler desteklenir
- **Klavye**: Gyro simülasyonu (I/J/K/L tuşları)

### NFC (amiibo)

```bash
# USB NFC okuyucu gerekli
# Desteklenen: ACR122U, PN532

# Test
nfc-list
```

## 🔐 Yasal Uyarı

⚠️ **ÖNEMLİ**: 

- Sadece **sahip olduğunuz** oyunları kullanın
- Oyun dump'ları kendi konsolunuzdan alınmalı
- Korsan içerik kullanmayın
- Nintendo'nun telif haklarına saygı gösterin

## 📚 Kaynaklar

- [Cemu Wiki](https://cemu.cfw.guide/)
- [Wii U Homebrew](https://wiiubrew.org/)
- [Dumping Guide](https://cemu.cfw.guide/using-dumping-tools)
- [Compatibility List](https://compat.cemu.info/)

## 🆘 Destek

Sorunlarınız için:

1. Logları kontrol edin: `journalctl -u wiiu-launcher`
2. Cemu versiyonunu kontrol edin: `/opt/cafeos/bin/cemu --version`
3. GitHub Issues'da sorun bildirin
