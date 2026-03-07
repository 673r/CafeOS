# CafeOS Derleme Rehberi

Bu rehber, CafeOS'u sıfırdan derlemeniz için detaylı adımları içerir.

## Ön Hazırlık

### macOS Gereksinimleri

- Docker Desktop yüklü olmalı
- En az 20GB boş disk alanı

### 1. Docker Ortamını Başlat

```bash
docker-compose up -d
docker-compose exec cafeos-builder bash
```

### 2. Buildroot'u Yapılandır

```bash
cd /home/builder/buildroot
export BR2_EXTERNAL=/home/builder/cafeos-external
make cafeos_rpi_defconfig
```

### 3. Derle

```bash
make -j$(nproc)
```

Derleme 2-4 saat sürebilir. Çıktı: `output/images/sdcard.img`

### 4. SD Karta Yaz

```bash
# macOS'ta
diskutil list
diskutil unmountDisk /dev/diskX
sudo dd if=output/images/sdcard.img of=/dev/rdiskX bs=4m
diskutil eject /dev/diskX
```

## Sorun Giderme

- **Derleme hatası**: `make clean` sonrası tekrar deneyin
- **Docker problemi**: Container'ı yeniden başlatın
- **SD kart boot etmiyor**: Image yazımını kontrol edin
