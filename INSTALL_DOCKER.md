# Docker Desktop Kurulum Rehberi

CafeOS'u derlemek için Docker Desktop gerekiyor.

## 🚀 Hızlı Kurulum

### 1. Docker Desktop İndir

**Apple Silicon (M1/M2/M3):**
```bash
open https://desktop.docker.com/mac/main/arm64/Docker.dmg
```

**Intel Mac:**
```bash
open https://desktop.docker.com/mac/main/amd64/Docker.dmg
```

Veya tarayıcıdan: https://www.docker.com/products/docker-desktop/

### 2. Kur ve Başlat

1. İndirilen `Docker.dmg` dosyasını aç
2. Docker'ı Applications klasörüne sürükle
3. Applications'dan Docker'ı başlat
4. İlk açılışta izinleri onayla
5. Docker Desktop açılana kadar bekle (üst menü çubuğunda Docker ikonu görünecek)

### 3. Doğrula

Terminal'de:

```bash
docker --version
# Docker version 24.0.x görmelisin

docker compose version
# Docker Compose version v2.x.x görmelisin
```

### 4. CafeOS Build

```bash
cd /Users/mustafacillioglu/Documents/GitHub/CafeOS

# Docker container'ı başlat
make docker-up

# UTM için ISO oluştur
make utm-iso
```

## ⚡ Alternatif: Docker Olmadan

Eğer Docker kurmak istemiyorsan:

```bash
./build-local.sh
```

**Not:** Local build daha karmaşık ve hata verme olasılığı yüksek. Docker önerilir.

## 🐛 Sorun Giderme

### "Docker daemon is not running"

Docker Desktop'ı başlat:
```bash
open -a Docker
```

Birkaç saniye bekle, sonra tekrar dene.

### "Cannot connect to Docker daemon"

```bash
# Docker'ı yeniden başlat
killall Docker
open -a Docker
```

### "Permission denied"

```bash
# Docker grubuna ekle (genelde gerekli değil)
sudo dscl . -append /Groups/docker GroupMembership $(whoami)
```

## 💡 Docker Desktop Ayarları

Önerilen ayarlar (Docker Desktop → Settings):

**Resources:**
- CPUs: 4-6
- Memory: 8GB
- Disk: 60GB

**General:**
- ✅ Start Docker Desktop when you log in
- ✅ Use Docker Compose V2

## 📊 Disk Alanı

Docker için gerekli alan:
- Docker Desktop: ~2GB
- Build cache: ~10GB
- CafeOS build: ~15GB
- **Toplam: ~30GB**

## 🚀 Hazır!

Docker kurduktan sonra:

```bash
make docker-up
make utm-iso
```

1-2 saat sonra ISO hazır olacak! ☕
