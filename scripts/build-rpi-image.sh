#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=scripts/env.sh
source "$SCRIPT_DIR/env.sh"

ARCH="${ARCH:-arm64}"
OUT_DIR="$CAFEOS_ROOT/build/out/$ARCH"
ROOTFS_SRC="$OUT_DIR/rootfs.ext4"
IMG_OUT="${OUT_IMG:-$OUT_DIR/cafeos-rpi-${ARCH}.img}"
FW_CACHE="${RPI_FW_DIR:-$CAFEOS_ROOT/build/cache/rpi-firmware}"
DRY_RUN=0

usage() {
    cat <<EOF
Usage: $(basename "$0") [options]

Builds a flashable Raspberry Pi 4 / Pi 5 SD card image (MBR: FAT32 CAFEOS_BOOT + ext4 CAFEOS_ROOT)
directly from your existing Pure Wii NAND rootfs.ext4 without modifying rootfs.ext4.

Options:
  --fw-dir <path>   Directory containing extracted raspberrypi/firmware (with boot/ and modules/)
  --out <path>      Output .img path (default: $OUT_DIR/cafeos-rpi-${ARCH}.img)
  --dry-run         Validate inputs and print partition layout without creating the image
  -h, --help        Show this help
EOF
}

while [ $# -gt 0 ]; do
    case "$1" in
        --fw-dir)
            FW_CACHE="${2:-}"
            shift 2
            ;;
        --out)
            IMG_OUT="${2:-}"
            shift 2
            ;;
        --dry-run)
            DRY_RUN=1
            shift
            ;;
        -h|--help)
            usage
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            usage >&2
            exit 2
            ;;
    esac
done

if [ "$ARCH" != "arm64" ]; then
    echo "[CafeOS RPi] ERROR: Raspberry Pi image builder requires ARCH=arm64." >&2
    exit 1
fi

if [ ! -f "$ROOTFS_SRC" ]; then
    echo "[CafeOS RPi] ERROR: Missing $ROOTFS_SRC. Build OS and inject BYO-NAND first." >&2
    exit 1
fi

if pgrep -fl 'qemu-system|QEMULauncher' >/dev/null 2>&1; then
    echo "[CafeOS RPi] ERROR: Running QEMU/UTM VM detected; stop VM before reading rootfs.ext4." >&2
    exit 1
fi

BOOT_MB=256
ROOT_BYTES="$(stat -f%z "$ROOTFS_SRC" 2>/dev/null || stat -c%s "$ROOTFS_SRC")"
ROOT_MB=$(( (ROOT_BYTES + 1048575) / 1048576 ))
TOTAL_MB=$(( 4 + BOOT_MB + ROOT_MB + 4 ))

if [ "$DRY_RUN" -eq 1 ]; then
    cat <<EOF
[CafeOS RPi Dry-Run]
  Source rootfs : $ROOTFS_SRC (${ROOT_MB} MiB)
  Firmware cache: $FW_CACHE
  Output image  : $IMG_OUT (${TOTAL_MB} MiB MBR)
  Partition 1   : ${BOOT_MB} MiB FAT32 (label=CAFEOS_BOOT, bootable) -> Pi 4/5 kernel8.img + kernel_2712.img + vc4-kms-v3d + silent cmdline
  Partition 2   : ${ROOT_MB} MiB ext4 (label=CAFEOS_ROOT) -> Copy of CafeOS Pure Wii NAND + RPi kernel modules
EOF
    exit 0
fi

# Fetch Raspberry Pi firmware/kernel/modules if not already cached
if [ ! -f "$FW_CACHE/boot/kernel8.img" ] || [ ! -d "$FW_CACHE/modules" ]; then
    echo "[CafeOS RPi] Downloading Raspberry Pi 4/5 firmware + 64-bit kernels (shallow tarball)..."
    mkdir -p "$FW_CACHE"
    TMP_TAR="$CAFEOS_ROOT/build/cache/rpi-firmware.tar.gz"
    mkdir -p "$(dirname "$TMP_TAR")"
    if command -v curl >/dev/null 2>&1; then
        curl -fL --progress-bar "https://github.com/raspberrypi/firmware/archive/refs/heads/master.tar.gz" -o "$TMP_TAR"
    else
        echo "[CafeOS RPi] ERROR: curl not found and --fw-dir not provided." >&2
        exit 1
    fi
    tar -xzf "$TMP_TAR" --strip-components=1 -C "$FW_CACHE" \
        'firmware-master/boot' 'firmware-master/modules'
    rm -f "$TMP_TAR"
fi

for req in "$FW_CACHE/boot/kernel8.img" "$FW_CACHE/boot/fixup4.dat" "$FW_CACHE/boot/start4.elf"; do
    if [ ! -f "$req" ]; then
        echo "[CafeOS RPi] ERROR: Missing required firmware file: $req" >&2
        exit 1
    fi
done

REL_OUT="${IMG_OUT#"$CAFEOS_ROOT/"}"
REL_FW="${FW_CACHE#"$CAFEOS_ROOT/"}"
if [ "$REL_OUT" = "$IMG_OUT" ] || [ "$REL_FW" = "$FW_CACHE" ]; then
    echo "[CafeOS RPi] ERROR: Output path and firmware cache must reside under $CAFEOS_ROOT." >&2
    exit 1
fi

echo "[CafeOS RPi] Assembling $IMG_OUT inside ARM64 builder container..."
docker run --rm --privileged --platform linux/arm64 -v "$CAFEOS_ROOT:/workspace" cafeos-builder:arm64 bash -s "$REL_OUT" "$REL_FW" "$BOOT_MB" <<'DOCKER_EOF'
set -euo pipefail
REL_OUT="$1"
REL_FW="$2"
BOOT_MB="$3"
WORKSPACE="/workspace"
ROOTFS_SRC="$WORKSPACE/build/out/arm64/rootfs.ext4"
IMG_OUT="$WORKSPACE/$REL_OUT"
FW_DIR="$WORKSPACE/$REL_FW"
WORK="/tmp/cafeos-rpi-work"

cleanup() {
    umount "$WORK/mnt_root" >/dev/null 2>&1 || true
    rm -rf "$WORK"
}
trap cleanup EXIT

rm -rf "$WORK"
mkdir -p "$WORK/boot_stage/overlays" "$WORK/mnt_root"

# 1. Stage Raspberry Pi 4 & Pi 5 boot partition payload
for pat in \
    bootcode.bin fixup4*.dat start4*.elf kernel8.img kernel_2712.img \
    bcm2711-rpi-*.dtb bcm2712-rpi-*.dtb; do
    for f in "$FW_DIR/boot"/$pat; do
        [ -f "$f" ] && cp -a "$f" "$WORK/boot_stage/"
    done
done
if [ -d "$FW_DIR/boot/overlays" ]; then
    for f in "$FW_DIR/boot/overlays"/vc4*.dtbo "$FW_DIR/boot/overlays"/overlay_map.dtb "$FW_DIR/boot/overlays"/rpi-*; do
        [ -f "$f" ] && cp -a "$f" "$WORK/boot_stage/overlays/"
    done
fi

cat > "$WORK/boot_stage/config.txt" <<'EOF'
# CafeOS Pure Wii NAND Appliance (Raspberry Pi 4 / Pi 5 ARM64)
arm_64bit=1
dtoverlay=vc4-kms-v3d
max_framebuffers=2
hdmi_force_hotplug=1
disable_splash=1
dtparam=audio=on
dtparam=krnbt=on
EOF

cat > "$WORK/boot_stage/cmdline.txt" <<'EOF'
console=tty3 root=LABEL=CAFEOS_ROOT rootfstype=ext4 rootwait rw quiet loglevel=0 logo.nologo vt.global_cursor_default=0 systemd.show_status=false
EOF

truncate -s "${BOOT_MB}M" "$WORK/boot.fat"
mkfs.fat -F 32 -n CAFEOS_BOOT "$WORK/boot.fat" >/dev/null
mcopy -s -i "$WORK/boot.fat" "$WORK/boot_stage"/* ::/

# 2. Copy rootfs.ext4 and inject Raspberry Pi kernel modules into the copy
cp "$ROOTFS_SRC" "$WORK/rootfs.ext4"
e2fsck -fy "$WORK/rootfs.ext4" >/dev/null 2>&1 || [ $? -le 1 ]

# Ensure enough free space for RPi modules (~120 MiB)
ROOT_CUR_KB="$(du -k "$WORK/rootfs.ext4" | awk '{print $1}')"
resize2fs "$WORK/rootfs.ext4" "$(( ROOT_CUR_KB / 1024 + 192 ))M" >/dev/null
e2fsck -fy "$WORK/rootfs.ext4" >/dev/null 2>&1 || [ $? -le 1 ]

mount -o loop "$WORK/rootfs.ext4" "$WORK/mnt_root"
mkdir -p "$WORK/mnt_root/lib/modules"
for moddir in "$FW_DIR/modules"/*-v8* "$FW_DIR/modules"/*_2712*; do
    [ -d "$moddir" ] || continue
    bname="$(basename "$moddir")"
    rm -rf "$WORK/mnt_root/lib/modules/$bname"
    cp -a "$moddir" "$WORK/mnt_root/lib/modules/"
done
sync
umount "$WORK/mnt_root"
e2fsck -fy "$WORK/rootfs.ext4" >/dev/null 2>&1 || [ $? -le 1 ]

ROOT_FINAL_BYTES="$(stat -c%s "$WORK/rootfs.ext4")"
ROOT_FINAL_MB=$(( (ROOT_FINAL_BYTES + 1048575) / 1048576 ))
TOTAL_MB=$(( 4 + BOOT_MB + ROOT_FINAL_MB + 2 ))

mkdir -p "$(dirname "$IMG_OUT")"
rm -f "$IMG_OUT"
truncate -s "${TOTAL_MB}M" "$IMG_OUT"
sfdisk "$IMG_OUT" <<EOF >/dev/null
label: dos
start=8192, size=$((BOOT_MB * 2048)), type=c, bootable
start=$(((4 + BOOT_MB) * 2048)), size=$((ROOT_FINAL_MB * 2048)), type=83
EOF

dd if="$WORK/boot.fat" of="$IMG_OUT" bs=1M seek=4 conv=notrunc status=none
dd if="$WORK/rootfs.ext4" of="$IMG_OUT" bs=1M seek=$((4 + BOOT_MB)) conv=notrunc status=none
ls -lh "$IMG_OUT"
DOCKER_EOF

cat <<EOF
[CafeOS RPi] Done! Flash to your microSD card with Raspberry Pi Imager (Use custom) or:
  diskutil list
  diskutil unmountDisk /dev/diskN
  sudo dd if="$IMG_OUT" of=/dev/rdiskN bs=4m status=progress
EOF
