# Cafe OS — Detaylı Sistem Mimarisi, Süreçler, Bellek Haritası ve Sistem Kütüphaneleri Teknik Dokümantasyonu

Bu belge, Nintendo Wii U konsolunun işletim sistemi olan **Cafe OS** mimarisini, süreç yalıtım mekanizmalarını, donanım önyükleme adımlarını, executable binary formatlarını, sistem kütüphane ekosistemini ve fiziksel/sanal bellek haritalarını inceleyen referans dokümanıdır ve **CafeOS Linux Appliance** katman eşlemesini içerir.

## CafeOS Linux Appliance Eşleme Tablosu (x86_64 / arm64)

| Orijinal Cafe OS / Wii U Bileşeni | CafeOS Linux Karşılığı | Konum |
|---|---|---|
| **Cafe OS Kernel (Supervisor / MMU / W^X)** | Minimal Linux Çekirdeği + `systemd` süreç izolasyonu | Çekirdek / `systemd` |
| **ARM CAFE-IOS & `/dev/mcp` (Master Control Process)** | `cafe-iosd` arka plan servisi (`/run/cafeos/dev/mcp` Unix IPC soketi) | `services/cafe-iosd/` |
| **RAMPID (0..7) & PFID (0..31) Yuvaları** | `cafe-iosd` canlı RAMPID/PFID süreç kayıt tablosu & `MCP_MemBlockSwitchToForeground` | `services/cafe-iosd/src/main.c` |
| **`coreinit.rpl` / `proc_ui.rpl` / `sysapp.rpl`** | `cafe_ipc.c` + `state.c` + `sys_backend.c` (IPC, thread/zaman, oyun yaşam döngüsü) | `shell/src/` |
| **`gx2.rpl` / `dc.rpl` (Display)** | `cage` Wayland compositor + SDL2 + DRM/KMS (`virtio-gpu` / Mesa) | `shell/src/ui_render.c` |
| **`sndcore2.rpl` (Audio)** | PipeWire + WirePlumber + SDL2 prosedürel PCM sentezleyici | `shell/src/audio.c` |
| **`vpad.rpl` / `padscore.rpl` / `nsyskbd.rpl`** | `evdev` / `hid-wiimote` udev kuralları + BlueZ + SDL2 GameController/Mouse/Keyboard | `os/rootfs-overlay/etc/udev/rules.d/51-wiimote.rules` |
| **PFID 5 (`COS-HBM` HOME Menu)** | `SCREEN_HOME_MENU` sistem overlay menüsü (`H` / `Home` / `Guide`) | `shell/src/ui_render.c` |
| **PFID 6 (`COS-ERROR` / `erreula.rpl` / `OSFatal`)** | `SCREEN_ERROR_DISPLAY` sistem hata ekranı | `shell/src/ui_render.c` |
| **`nn_act.rpl` (User Accounts)** | Avatar Plaza (`profiles.dat`) | `shell/src/state.c` |
| **`nn_pdm.rpl` (Play Data Manager)** | Message Board oyun/sistem olay kaydı (`messages.log`) | `shell/src/state.c` |
| **`nn_cmpt.rpl` (vWii / Wii Uyumluluk Modu)** | Dolphin çekirdeği (`dolphin-emu`) + BYO-NAND yükleyici | `shell/src/sys_backend.c` |

---

## 1. Genel Bakış ve Sistem Mimarisi

### Cafe OS Tanımı
**Cafe OS**, Wii U konsolunun Wii U çalışma modunda Espresso kod adlı PowerPC mimarili çok çekirdekli işlemcisi üzerinde çalışan ana işletim sistemidir:
- **Cafe OS Çekirdeği (Kernel):** Supervisor modunda çalışan ve donanım yalıtımı sağlayan mikroçekirdek katmanı.
- **Çalıştırılabilir Yükleyici (`loader.elf`):** Süreç başlatma ve dinamik kütüphane bağlama işlemlerini yöneten sistem bileşeni.
- **Dinamik Sistem Kütüphaneleri (`.rpl`):** İşletim sistemi servislerini (grafik, ses, girdi, dosya sistemi vb.) modüler olarak sağlayan dinamik bağlama kitaplıkları.
- **Sistem Süreçleri:** HOME Menu, Error Display ve System Settings gibi izolasyon seviyesi yüksek kullanıcı alanı uygulamaları.

### Wii (Revolution OS) ile Mimari Farkı
Wii konsolundaki Revolution OS tasarımında her oyun işletim sisteminin statik bir kopyasını kendi yürütülebilir dosyası içinde barındırır ve süreçler arası yalıtım bulunmaz. Wii U platformunda tüm uygulamalar ortak bir çekirdek gözetiminde, korumalı adres alanlarında tam izole yürütülür; `CAFE-IOS` düşük seviyeli platform katmanıdır.

### Çift İşlemcili Mimari ve Önyükleme Zinciri
1. **(ARM) `boot0`:** Starbuck Mask ROM'da yer alır, `boot1` imajını yükler ve ancast SHA-1 özetini doğrular.
2. **(ARM) `boot1`:** NAND ilk bloğundan `IOSU` imajını okur ve doğrular.
3. **(ARM) `IOSU (CAFE-IOS)`:** ARM mikroçekirdeği; Cafe OS imajını RAM'e yükler, PowerPC reset hattını kaldırır.
4. **(PPC) Espresso Boot ROM:** Cafe OS ancast SHA-1 doğrulaması.
5. **(PPC) Cafe OS:** Doğrulanmış mikroçekirdek yürütülür.

### CAFE-IOS IPC ve `/dev/mcp` (Master Control Process)
- En fazla **8.000 başlık (title)** tanımlaması ve indekslenmesini destekler.
- Kritik `ioctl` işlevleri: `StartHeartBeatMonitor` (`0x10`), `MCP_GetEnvironmentVariable` (`0x20`), `GetMasterTitleInfo` (`0x4A`), `MCP_CloseTitle` (`0x50`), `MCP_PrepareTitle` (`0x51`), `PrepareTitleAsync` (`0x52`), `MCP_LoadFile` (`0x53`), `MCP_GetFileLength` (`0x57`), `GetLaunchParameters` (`0x5A`), `MCP_MemBlockSwitchToForeground` (`0x5C`), `MCP_SetSystemTime` (`0x60`), `MCP_GetAbsoluteSystemTime` (`0x61`), `MCP_SetPowerButtonEnabled` (`0x63`), `MCP_MemBlockSetPidStartAddr` (`0x210`).
- `cos.xml` yetenek maskeleri: `MCP_CAPABILITY_COMPAT`, `MCP_CAPABILITY_TITLE_MANAGEMENT`, `MCP_CAPABILITY_SYSTEM`, `MCP_CAPABILITY_INFO`, `MCP_CAPABILITY_IVS`, `MCP_CAPABILITY_COMPAT_SAVE`, `MCP_CAPABILITY_AOC`, `MCP_CAPABILITY_CRASH_LOG`, `MCP_CAPABILITY_WAGON`, `MCP_CAPABILITY_AOC_LOCK`, `MCP_CAPABILITY_PATCH`.

---

## 2. Çekirdek, Bellek Koruması ve Codegen (`0x01800000`)
- Kullanıcı modu yalıtımı + donanımsal **W^X (Write XOR Execute)**.
- JIT Codegen alanı `0x01800000`: `OSSwitchSecCodeGenMode()`, `OSCodegenCopy()` (Syscall `0x7800`), `0x4e00` (`OSGetCodegenVirtAddrRange`), `0x7600`, `0x7700`.

---

## 3. Süreç (Process) Mimarisi: RAMPID ve PFID

### RAMPID Tablosu
| RAMPID | Açıklama | IOS Adı | MEM2-B Fiziksel Bellek Aralığı (Boyut) |
|---|---|---|---|
| `0` | Cafe OS (Çekirdek) | `COS-KERNEL` | MEM0 (`0x08000000–0x0811FFFF`) / Kernel Heap (`0x1B800000`) |
| `1` | `root.rpx` | `COS-ROOT` | `0x30000000 – 0x31FFFFFF` (32 MiB) |
| `2` | Ayrılmış | `COS-02` | — |
| `3` | Ayrılmış | `COS-03` | — |
| `4` | Overlay / Arka Plan Uygulaması | `COS-OVERLAY` | `0x34000000 – 0x4FFFFFFF` (448 MiB) |
| `5` | HOME Menu | `COS-HBM` | `0x28000000 – 0x2FFFFFFF` (128 MiB) |
| `6` | Hata Ekranı | `COS-ERROR` | `0x33000000 – 0x33FFFFFF` (16 MiB) |
| `7` | Ön Plan Uygulaması | `COS-MASTER` | `0x50000000 – 0x8FFFFFFF` (1 GiB; Devkit: +1 GiB) |

### PFID Tablosu
- `0`: Cafe OS kernel (`RAMPID 0`)
- `1`: `root.rpx` (`RAMPID 1`)
- `2`: Wii U Menu (`RAMPID 7`)
- `3`: Nintendo TVii
- `4`: E-Manual
- `5`: HOME Menu (`RAMPID 5`)
- `6`: Error Display (`RAMPID 6`)
- `7`: Miiverse Post App
- `8`: Internet Browser (`RAMPID 4`)
- `9`: Miiverse
- `10`: Nintendo eShop
- `11`: COS-FLV
- `12`: Download Manager
- `15`: Game (Oyun) (`RAMPID 7`)
- `16`: AOC Overlay App
- `17`: amiibo Settings
- `31`: Test Overlay

---

## 4. `loader.elf` ve `.rpl` / `.rpx` Formatı
- Zlib sıkıştırılmış kesimler, Program Header yok, `.fexports`/`.dexports` ve `.fimport_*`/`.dimport_*` sembol bağlama tabloları.
- `loader.elf` sanal `0x01000000` adresine eşlenir; önce `coreinit.rpl`, ardından ikincil `.rpl` ve `.rpx` imajını yükler.

## 5. Sistem Kütüphaneleri (`.rpl`) ve Bellek Haritası
- 65 sistem modülü: `coreinit`, `dmae`, `drmapp`, `erreula`, `nio_prof`, `proc_ui`, `swkbd`, `sysapp`, `nn_cmpt`, `nn_hai`, `nn_sl`, `nn_spm`, `nn_save`, `nn_temp`, `nn_vctl`, `gx2`, `avm`, `dc`, `tve`, `tcl`, `h264`, `uvd`, `nsysuvd`, `snd_core`, `snd_user`, `sndcore2`, `snduser2`, `mic`, `usb_mic`, `uac`, `uac_rpl`, `vpad`, `vpadbase`, `padscore`, `nn_ccr`, `nsysccr`, `camera`, `uvc`, `nn_hpad`, `nsyshid`, `nsyskbd`, `nsysuhs`, `nfc`, `ntag`, `nn_nfp`, `nsysnet`, `nlibcurl`, `nlibnss`, `nlibnss2`, `nn_ac`, `nn_acp`, `nn_act`, `nn_aoc`, `nn_boss`, `nn_dlp`, `nn_ec`, `nn_fp`, `nn_idbe`, `nn_ndm`, `nn_nets2`, `nn_nim`, `nn_olv`, `nn_pdm`, `nn_uds`, `lzma920`, `zlib125`.
- Fiziksel bellek katmanları: **MEM1** (`0x00000000`, 32 MiB), **MEM0** (`0x08000000–0x082DFFFF`), **MMIO** (`0x0C000000` / `0x0D000000`), **MEM2** (`0x10000000–0xCFFFFFFF`, 2 GiB DDR3), **SRAM0/1**.
- Sanal adres haritası: `0x01000000` (loader/rpl), `0x01800000` (Codegen), `0x02000000` (`.rpx` kod), `0x10000000` (heap/veri), `0xA0000000` (overlay), `0xFC200000` (GX2 MMIO), `0xFF200000` (Kernel Heap), `0xFFFE0000` (Per-thread data).
