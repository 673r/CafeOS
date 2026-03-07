# CafeOS Changelog

## [2.0.0] - Wii U Emulation Edition - 2026-03-07

### 🎮 Major Features

#### Wii U Emulation Support
- **Cemu Integration**: Raspberry Pi 4 için optimize edilmiş Cemu emülatörü
- **Game Launcher**: Qt6 tabanlı native Wii U oyun launcher
  - Otomatik oyun tarama (RPX, WUD, WUX)
  - Game metadata ve icon gösterimi
  - DLC ve update desteği
  - Grid-based UI (Wii U tarzı)
- **Controller Emulation**: 
  - Klavye mapping
  - USB gamepad desteği
  - Wii U GamePad emülasyonu
- **Performance**: 2D oyunlar 60 FPS, 3D oyunlar 20-45 FPS

#### System Components
- `src/wiiu-launcher/`: Tam özellikli oyun launcher
  - `gamemanager.cpp`: Oyun tarama ve yönetim
  - `cemubackend.cpp`: Cemu process kontrolü
  - QML UI: Wii U benzeri dark theme
- `buildroot/package/cemu/`: Cemu Buildroot paketi
- `systemd/wiiu-launcher.service`: Launcher servisi

### 📚 Documentation
- `README_WIIU.md`: Wii U emülasyon odaklı README
- `docs/WIIU_EMULATION.md`: Detaylı emülasyon rehberi
- `CHANGELOG.md`: Bu dosya

### 🔧 Technical Changes
- Buildroot defconfig: Cemu bağımlılıkları eklendi
  - Boost, glslang, libzip, SDL2
- Post-build script: Oyun dizinleri otomatik oluşturma
- Shell: "Wii U Games" uygulaması birinci sıraya
- Mesa3D: OpenGL 4.5 override

### 🐛 Known Issues
- Ağır 3D oyunlar düşük FPS (15-25)
- Shader derleme ilk çalıştırmada yavaş
- Bazı oyunlar grafik hataları gösterebilir

---

## [1.0.0] - Initial Release - 2026-03-07

### ✨ Features
- **Buildroot-based System**: Minimal Linux dağıtımı
- **Native Qt Shell**: EGLFS üzerinde çalışan launcher
- **Silent Boot**: Plymouth splash screen
- **Systemd Integration**: Otomatik shell başlatma
- **Docker Build Environment**: macOS desteği

### 📦 Components
- Raspberry Pi 4 desteği
- Qt6 EGLFS platform
- Mesa3D V3D sürücüleri
- Plymouth boot splash
- Systemd init

### 📚 Documentation
- README.md
- QUICKSTART.md
- docs/BUILD_GUIDE.md
- docs/ARCHITECTURE.md
- docs/DEVELOPMENT.md
