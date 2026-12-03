#!/usr/bin/env bash
set -euo pipefail

TARGET_ARCH="${TARGET_ARCH:-$(dpkg --print-architecture)}"
SUITE="${DEBIAN_SUITE:-trixie}"
WORKSPACE="/workspace"
OUT_DIR="$WORKSPACE/build/out/$TARGET_ARCH"
WORK_DIR="/tmp/cafeos-work/$TARGET_ARCH"
ROOTFS_DIR="$WORK_DIR/rootfs"

cleanup() {
    rm -rf "$WORK_DIR"
}
trap cleanup EXIT

echo "[CafeOS Build] Target architecture: $TARGET_ARCH (Debian $SUITE)"

mkdir -p "$OUT_DIR" "$WORK_DIR"
rm -rf "$ROOTFS_DIR"
mkdir -p "$ROOTFS_DIR"

# 1. Compile cafeos-shell, cafe-iosd, and cafeos-gpu-probe
echo "[CafeOS Build] Compiling cafeos-shell, cafe-iosd, cafeos-gpu-probe, and pad tools..."
make -C "$WORKSPACE/shell" clean all
make -C "$WORKSPACE/services/cafe-iosd" clean all
mkdir -p "$WORKSPACE/os/tools/build"
gcc -O2 -Wall -Wextra -o "$WORKSPACE/os/tools/build/cafeos-gpu-probe" "$WORKSPACE/os/tools/cafeos-gpu-probe.c"
gcc -O2 -Wall -Wextra -o "$WORKSPACE/os/tools/build/cafeos-pad-bridge" "$WORKSPACE/os/tools/cafeos-pad-bridge.c"
gcc -O2 -Wall -Wextra -o "$WORKSPACE/os/tools/build/cafeos-pad-probe" "$WORKSPACE/os/tools/cafeos-pad-probe.c" $(pkg-config --cflags --libs sdl2)
gcc -O2 -Wall -Wextra -shared -fPIC -o "$WORKSPACE/os/tools/build/libcafeos-dolphin-noesc.so" "$WORKSPACE/os/tools/cafeos-dolphin-noesc.c" -lX11 -ldl

# 2. Bootstrap minimal Debian appliance rootfs
KERNEL_PKG="linux-image-$TARGET_ARCH"
BASE_PKGS=(
    systemd systemd-sysv libpam-systemd dbus udev kmod initramfs-tools
    "$KERNEL_PKG" sudo locales iproute2 rfkill
    cage seatd libgl1-mesa-dri libegl-mesa0 mesa-vulkan-drivers libsdl2-2.0-0 libsdl2-ttf-2.0-0
    fonts-dejavu-core
    pipewire pipewire-alsa wireplumber alsa-utils
    bluez bluez-firmware network-manager wpasupplicant wireless-regdb exfatprogs
    firmware-brcm80211 firmware-realtek firmware-iwlwifi firmware-atheros firmware-mediatek firmware-linux-free
)

PKG_CSV="$(IFS=,; echo "${BASE_PKGS[*]}")"
echo "[CafeOS Build] Running mmdebstrap ($SUITE, $TARGET_ARCH)..."
mmdebstrap \
    --variant=minbase \
    --components=main,non-free-firmware \
    --architectures="$TARGET_ARCH" \
    --aptopt='APT::Install-Recommends "false"' \
    --aptopt='APT::Install-Suggests "false"' \
    --include="$PKG_CSV" \
    "$SUITE" "$ROOTFS_DIR" http://deb.debian.org/debian

# 3. Attempt optional Dolphin Emulator installation (best-effort per arch)
echo "[CafeOS Build] Checking dolphin-emu availability..."
if chroot "$ROOTFS_DIR" /usr/bin/apt-get update && \
   chroot "$ROOTFS_DIR" /usr/bin/apt-get install -y --no-install-recommends dolphin-emu; then
    echo "[CafeOS Build] dolphin-emu installed successfully."
else
    echo "[CafeOS Build] WARN: dolphin-emu not installed automatically for $TARGET_ARCH (shell will still run cleanly)."
fi

# 4. Copy cafeos-shell, cafe-iosd, UI assets, and rootfs overlay
echo "[CafeOS Build] Installing cafeos-shell, cafe-iosd, UI assets, and rootfs overlay..."
install -D -m 0755 "$WORKSPACE/shell/build/cafeos-shell" "$ROOTFS_DIR/usr/bin/cafeos-shell"
install -D -m 0755 "$WORKSPACE/services/cafe-iosd/build/cafe-iosd" "$ROOTFS_DIR/usr/bin/cafe-iosd"
install -D -m 0755 "$WORKSPACE/os/tools/build/cafeos-gpu-probe" "$ROOTFS_DIR/usr/bin/cafeos-gpu-probe"
install -D -m 0755 "$WORKSPACE/os/tools/build/cafeos-pad-bridge" "$ROOTFS_DIR/usr/bin/cafeos-pad-bridge"
install -D -m 0755 "$WORKSPACE/os/tools/build/cafeos-pad-probe" "$ROOTFS_DIR/usr/bin/cafeos-pad-probe"
install -D -m 0644 "$WORKSPACE/os/tools/build/libcafeos-dolphin-noesc.so" "$ROOTFS_DIR/usr/lib/libcafeos-dolphin-noesc.so"
mkdir -p "$ROOTFS_DIR/usr/share/cafeos/ui" "$ROOTFS_DIR/usr/share/cafeos/shaders"
cp -a "$WORKSPACE/shell/assets/ui/"*.png "$ROOTFS_DIR/usr/share/cafeos/ui/"
cp -a "$WORKSPACE/os/rootfs-overlay/." "$ROOTFS_DIR/"
chmod 0755 "$ROOTFS_DIR/usr/local/bin/cafeos-session.sh" "$ROOTFS_DIR/usr/local/bin/cafeos-launch-dolphin.sh" "$ROOTFS_DIR/usr/local/bin/cafeos-sysctl.sh"
chmod 0440 "$ROOTFS_DIR/etc/sudoers.d/cafeos"

# 5. Configure hostname, user, services, fstab, and initramfs modules
echo "cafeos" > "$ROOTFS_DIR/etc/hostname"
cat > "$ROOTFS_DIR/etc/hosts" <<'EOF'
127.0.0.1 localhost
127.0.1.1 cafeos
::1 localhost ip6-localhost ip6-loopback
EOF

cat > "$ROOTFS_DIR/etc/fstab" <<'EOF'
LABEL=CAFEOS_ROOT / ext4 defaults,noatime 0 1
EOF

cat >> "$ROOTFS_DIR/etc/initramfs-tools/modules" <<'EOF'
virtio_blk
virtio_pci
virtio_gpu
virtio_net
xhci_pci
usbhid
ext4
hid-wiimote
hid-playstation
hid-nintendo
xpad
EOF

chroot "$ROOTFS_DIR" /bin/bash -e <<'CHROOT_EOF'
if ! id -u cafeos >/dev/null 2>&1; then
    useradd -m -s /bin/bash cafeos
fi
for grp in video input render audio netdev bluetooth plugdev seatd _seatd; do
    if getent group "$grp" >/dev/null 2>&1; then
        usermod -aG "$grp" cafeos
    fi
done

mkdir -p /var/lib/cafeos/games /var/lib/cafeos/nand /media
chown -R cafeos:cafeos /var/lib/cafeos

for unit in \
    getty@tty1.service getty@tty2.service getty@tty3.service \
    getty@tty4.service getty@tty5.service getty@tty6.service \
    console-getty.service cafe-iosd.service NetworkManager-wait-online.service \
    apt-daily.timer apt-daily-upgrade.timer dpkg-db-backup.timer \
    fstrim.timer systemd-pstore.service; do
    systemctl disable "$unit" >/dev/null 2>&1 || true
    systemctl mask "$unit" >/dev/null 2>&1 || true
done
systemctl enable cafeos-games-mount.service || true
systemctl enable cafeos-pad-bridge.service || true
systemctl enable cafeos-shell.service
systemctl enable NetworkManager.service || true
systemctl enable bluetooth.service || true
ln -sf /usr/lib/systemd/system/bluetooth.service /etc/systemd/system/multi-user.target.wants/bluetooth.service
systemctl enable seatd.service || true

update-initramfs -u -k all
rm -rf /var/cache/apt/archives/*.deb /var/lib/apt/lists/* /usr/share/doc/* /usr/share/man/* /usr/share/info/*
CHROOT_EOF

# 6. Export kernel & initrd for direct QEMU boot and ensure stable /boot symlinks
VMLINUZ_PATH="$(find "$ROOTFS_DIR/boot" -maxdepth 1 -name 'vmlinuz-*' | head -n 1)"
INITRD_PATH="$(find "$ROOTFS_DIR/boot" -maxdepth 1 -name 'initrd.img-*' | head -n 1)"
if [ -z "$VMLINUZ_PATH" ] || [ -z "$INITRD_PATH" ]; then
    echo "[CafeOS Build] ERROR: Kernel or initrd not found in $ROOTFS_DIR/boot" >&2
    exit 1
fi
cp "$VMLINUZ_PATH" "$OUT_DIR/vmlinuz"
cp "$INITRD_PATH" "$OUT_DIR/initrd.img"
ln -sf "$(basename "$VMLINUZ_PATH")" "$ROOTFS_DIR/boot/vmlinuz"
ln -sf "$(basename "$INITRD_PATH")" "$ROOTFS_DIR/boot/initrd.img"

# 7. Build ext4 rootfs image without loop mounts
ROOTFS_MB="$(du -sm "$ROOTFS_DIR" | awk '{print $1}')"
IMG_EXT4_MB=$((ROOTFS_MB + 192))
echo "[CafeOS Build] Packing rootfs.ext4 (${IMG_EXT4_MB} MiB for ${ROOTFS_MB} MiB payload)..."
rm -f "$OUT_DIR/rootfs.ext4"
truncate -s "${IMG_EXT4_MB}M" "$OUT_DIR/rootfs.ext4"
mkfs.ext4 -F -L CAFEOS_ROOT -d "$ROOTFS_DIR" "$OUT_DIR/rootfs.ext4" >/dev/null
rm -rf "$ROOTFS_DIR"

# 8. Optionally build standalone UEFI-bootable GPT disk image (ESP + rootfs)
if [ "${BUILD_GPT_IMG:-0}" = "1" ]; then
echo "[CafeOS Build] Building UEFI GPT disk image cafeos-${TARGET_ARCH}.img..."
ESP_MB=64
ESP_IMG="$WORK_DIR/esp.fat"
DISK_IMG="$OUT_DIR/cafeos-${TARGET_ARCH}.img"
rm -f "$ESP_IMG" "$DISK_IMG"

truncate -s "${ESP_MB}M" "$ESP_IMG"
mkfs.fat -F 32 -n CAFEOS_EFI "$ESP_IMG" >/dev/null

if [ "$TARGET_ARCH" = "arm64" ]; then
    GRUB_FMT="arm64-efi"
    EFI_NAME="BOOTAA64.EFI"
    GRUB_MODS="part_gpt fat ext2 normal linux boot configfile search search_label echo all_video gfxterm efi_gop"
else
    GRUB_FMT="x86_64-efi"
    EFI_NAME="BOOTX64.EFI"
    GRUB_MODS="part_gpt fat ext2 normal linux boot configfile search search_label echo all_video gfxterm efi_gop efi_uga"
fi

grub-mkimage -O "$GRUB_FMT" -o "$WORK_DIR/$EFI_NAME" -p "/EFI/BOOT" $GRUB_MODS
cat > "$WORK_DIR/grub.cfg" <<'EOF'
set timeout=1
set default=0
search --no-floppy --label --set=root CAFEOS_ROOT
menuentry "CafeOS (Wii Edition)" {
    linux /boot/vmlinuz root=LABEL=CAFEOS_ROOT rw quiet loglevel=0 rd.systemd.show_status=false systemd.show_status=false vt.global_cursor_default=0
    initrd /boot/initrd.img
}
EOF

mmd -i "$ESP_IMG" ::/EFI ::/EFI/BOOT
mcopy -i "$ESP_IMG" "$WORK_DIR/$EFI_NAME" "::/EFI/BOOT/$EFI_NAME"
mcopy -i "$ESP_IMG" "$WORK_DIR/grub.cfg" "::/EFI/BOOT/grub.cfg"

# Assemble GPT disk: 1 MiB header + 64 MiB ESP + IMG_EXT4_MB rootfs + 2 MiB tail
TOTAL_MB=$((1 + ESP_MB + IMG_EXT4_MB + 2))
truncate -s "${TOTAL_MB}M" "$DISK_IMG"
sfdisk "$DISK_IMG" <<EOF >/dev/null
label: gpt
start=2048, size=$((ESP_MB * 2048)), type=C12A7328-F81F-11D2-BA4B-00A0C93EC93B, name="EFI"
start=$(((1 + ESP_MB) * 2048)), size=$((IMG_EXT4_MB * 2048)), type=0FC63DAF-8483-4772-8E79-3D69D8477DE4, name="CAFEOS_ROOT"
EOF

dd if="$ESP_IMG" of="$DISK_IMG" bs=1M seek=1 conv=notrunc status=none
dd if="$OUT_DIR/rootfs.ext4" of="$DISK_IMG" bs=1M seek=$((1 + ESP_MB)) conv=notrunc status=none
fi

# Clean work dir to save disk space
rm -rf "$WORK_DIR"

echo "[CafeOS Build] Done! Artifacts in $OUT_DIR:"
ls -lh "$OUT_DIR"
