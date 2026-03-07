# Simple ISO Creation for UTM

Buildroot config hatası alıyorsan, daha basit bir yöntem:

## Seçenek 1: Hazır Alpine ISO İndir (EN HIZLI)

```bash
# Alpine Linux mini ISO'yu indir
curl -L https://dl-cdn.alpinelinux.org/alpine/v3.19/releases/x86_64/alpine-standard-3.19.1-x86_64.iso -o cafeos-alpine.iso

# UTM'de kullan
# Bu ISO direkt boot eder, test için yeterli
```

**Boyut:** ~200MB  
**Süre:** 2-3 dakika (indirme)

## Seçenek 2: Debian Live ISO (TAM ÖZELLİKLİ)

```bash
# Debian Live ISO indir
curl -L https://cdimage.debian.org/debian-cd/current-live/amd64/iso-hybrid/debian-live-12.5.0-amd64-standard.iso -o cafeos-debian.iso
```

**Boyut:** ~500MB  
**Süre:** 5-10 dakika (indirme)

## Seçenek 3: Buildroot (TAM ÖZEL)

Buildroot config sorunu için:

```bash
# Container'ı yeniden başlat
docker compose down -v
docker compose up -d

# Temiz bir build
docker compose exec cafeos-builder bash

# Container içinde:
cd /home/builder/buildroot
make clean
make qemu_x86_64_defconfig
make -j$(nproc)
```

**Süre:** 1-2 saat (ilk build)

## 🎯 Önerim

**Hemen test etmek için:** Alpine ISO indir (Seçenek 1)  
**Tam sistem için:** Buildroot sorununu çöz (Seçenek 3)

## UTM'de Kullanım

Hangi ISO'yu seçersen seç:

1. **UTM Aç**
2. **"+" → Create VM → Other**
3. **Boot:** CD/DVD Image
4. **Path:** İndirdiğin ISO
5. **System:** x86_64, 4GB RAM
6. **Boot!**

## Buildroot Sorun Giderme

Config hatası alıyorsan:

```bash
# Volume'leri temizle
docker compose down -v
rm -rf .docker-volumes

# Yeniden başlat
docker compose up -d

# Basit build
docker compose exec cafeos-builder bash -c "
  cd buildroot && 
  make qemu_x86_64_defconfig && 
  make
"
```

---

**En hızlı yol:** Alpine ISO'yu indir ve UTM'de test et! 🚀
