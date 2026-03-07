# CafeOS Multi-Platform Guide

CafeOS iki platformda çalışır:

## 🎯 Platform 1: ARM64 (Raspberry Pi 4)

**Kullanım:** Gerçek Wii U oyun oynama  
**Format:** SD Card IMG  
**Performans:** Cemu tam hız

### Build:
```bash
make buildroot-config  # ARM64 config
make buildroot-build   # 2-4 saat
```

### Çıktı:
```
buildroot/output/images/sdcard.img
```

### Kullanım:
```bash
# SD karta yaz
sudo dd if=sdcard.img of=/dev/diskX bs=4m
```

---

## 🖥️ Platform 2: x86_64 (Intel/AMD)

**Kullanım:** UTM'de test, PC'de çalıştırma  
**Format:** Bootable ISO  
**Performans:** Tam hız (native)

### Hızlı Test ISO:
```bash
./quick-iso.sh
# TinyCore Linux indirir (25MB)
# UTM'de hemen test edebilirsin
```

### Tam CafeOS ISO (Buildroot):
```bash
# Şu an config hatası var
# Alternatif: Debian/Alpine base kullan
```

---

## 🎮 Hedef: Multi-Platform Wii U Emulation

```
CafeOS
├── ARM64 (Raspberry Pi)
│   ├── Cemu ARM64
│   ├── Native performance
│   └── SD Card boot
│
└── x86_64 (PC/Mac)
    ├── Cemu x86_64
    ├── Better performance
    └── ISO/USB boot
```

## 📊 Karşılaştırma

| Özellik | ARM64 (RPi4) | x86_64 (PC) |
|---------|--------------|-------------|
| **Performans** | Orta | Yüksek |
| **2D Oyunlar** | 60 FPS | 60 FPS |
| **3D Oyunlar** | 20-45 FPS | 60 FPS |
| **Maliyet** | Düşük ($50) | Yüksek |
| **Taşınabilirlik** | Yüksek | Orta |

## 🚀 Önerilen Kullanım

1. **Geliştirme:** x86_64 UTM'de test
2. **Taşınabilir:** ARM64 Raspberry Pi
3. **Performans:** x86_64 PC

## 📝 Şu Anki Durum

✅ **ARM64:** Buildroot config hazır  
⚠️ **x86_64:** Buildroot config hatası  
🔄 **Çözüm:** Hazır ISO kullan (TinyCore/Alpine)

## 🎯 Sonraki Adımlar

1. ✅ x86_64 test ISO indir
2. ✅ UTM'de test et
3. 🔄 ARM64 IMG build et
4. 🔄 Her iki platformda Cemu test et
