#!/usr/bin/env bash
set -euo pipefail

TARGET_ARCH="${TARGET_ARCH:-$(dpkg --print-architecture)}"
WORKSPACE="/workspace"
ROOTFS_IMG="$WORKSPACE/build/out/$TARGET_ARCH/rootfs.ext4"

if [ ! -f "$ROOTFS_IMG" ]; then
    echo "[CafeOS Sync] ERROR: $ROOTFS_IMG not found. Run full build-os.sh first." >&2
    exit 1
fi

echo "[CafeOS Sync] Compiling cafeos-shell, cafe-iosd, cafeos-gpu-probe, and pad tools..."
make -C "$WORKSPACE/shell" clean all
make -C "$WORKSPACE/services/cafe-iosd" clean all
mkdir -p "$WORKSPACE/os/tools/build"
gcc -O2 -Wall -Wextra -o "$WORKSPACE/os/tools/build/cafeos-gpu-probe" "$WORKSPACE/os/tools/cafeos-gpu-probe.c"
gcc -O2 -Wall -Wextra -o "$WORKSPACE/os/tools/build/cafeos-pad-bridge" "$WORKSPACE/os/tools/cafeos-pad-bridge.c"
gcc -O2 -Wall -Wextra -o "$WORKSPACE/os/tools/build/cafeos-pad-probe" "$WORKSPACE/os/tools/cafeos-pad-probe.c" $(pkg-config --cflags --libs sdl2)
gcc -O2 -Wall -Wextra -shared -fPIC -o "$WORKSPACE/os/tools/build/libcafeos-dolphin-noesc.so" "$WORKSPACE/os/tools/cafeos-dolphin-noesc.c" -lX11 -ldl

echo "[CafeOS Sync] Replaying/checking ext4 journal before injection..."
e2fsck -fy "$ROOTFS_IMG" || true
tune2fs -m 0 "$ROOTFS_IMG" >/dev/null 2>&1 || true

echo "[CafeOS Sync] Injecting binaries and CafeOS services into $ROOTFS_IMG via debugfs..."
debugfs -w "$ROOTFS_IMG" <<EOF
rm /usr/bin/cafeos-shell
write $WORKSPACE/shell/build/cafeos-shell /usr/bin/cafeos-shell
set_inode_field /usr/bin/cafeos-shell mode 0100755

rm /usr/bin/cafe-iosd
write $WORKSPACE/services/cafe-iosd/build/cafe-iosd /usr/bin/cafe-iosd
set_inode_field /usr/bin/cafe-iosd mode 0100755

rm /usr/bin/cafeos-gpu-probe
write $WORKSPACE/os/tools/build/cafeos-gpu-probe /usr/bin/cafeos-gpu-probe
set_inode_field /usr/bin/cafeos-gpu-probe mode 0100755

rm /usr/bin/cafeos-pad-bridge
write $WORKSPACE/os/tools/build/cafeos-pad-bridge /usr/bin/cafeos-pad-bridge
set_inode_field /usr/bin/cafeos-pad-bridge mode 0100755

rm /usr/bin/cafeos-pad-probe
write $WORKSPACE/os/tools/build/cafeos-pad-probe /usr/bin/cafeos-pad-probe
set_inode_field /usr/bin/cafeos-pad-probe mode 0100755

rm /usr/lib/libcafeos-dolphin-noesc.so
write $WORKSPACE/os/tools/build/libcafeos-dolphin-noesc.so /usr/lib/libcafeos-dolphin-noesc.so
set_inode_field /usr/lib/libcafeos-dolphin-noesc.so mode 0100644

rm /etc/systemd/system/cafe-iosd.service
symlink /etc/systemd/system/cafe-iosd.service /dev/null

rm /etc/systemd/system/multi-user.target.wants/cafe-iosd.service

rm /etc/systemd/system/cafeos-pad-bridge.service
write $WORKSPACE/os/rootfs-overlay/etc/systemd/system/cafeos-pad-bridge.service /etc/systemd/system/cafeos-pad-bridge.service
set_inode_field /etc/systemd/system/cafeos-pad-bridge.service mode 0100644

rm /etc/systemd/system/multi-user.target.wants/cafeos-pad-bridge.service
symlink /etc/systemd/system/multi-user.target.wants/cafeos-pad-bridge.service /etc/systemd/system/cafeos-pad-bridge.service

rm /etc/systemd/system/cafeos-shell.service
write $WORKSPACE/os/rootfs-overlay/etc/systemd/system/cafeos-shell.service /etc/systemd/system/cafeos-shell.service
set_inode_field /etc/systemd/system/cafeos-shell.service mode 0100644

rm /etc/systemd/system/cafeos-games-mount.service
write $WORKSPACE/os/rootfs-overlay/etc/systemd/system/cafeos-games-mount.service /etc/systemd/system/cafeos-games-mount.service
set_inode_field /etc/systemd/system/cafeos-games-mount.service mode 0100644

rm /etc/systemd/system/multi-user.target.wants/cafeos-games-mount.service
symlink /etc/systemd/system/multi-user.target.wants/cafeos-games-mount.service /etc/systemd/system/cafeos-games-mount.service

rm /etc/systemd/system/multi-user.target.wants/bluetooth.service
symlink /etc/systemd/system/multi-user.target.wants/bluetooth.service /usr/lib/systemd/system/bluetooth.service

rm /etc/systemd/system/graphical.target.wants/udisks2.service
rm /etc/systemd/system/udisks2.service
symlink /etc/systemd/system/udisks2.service /dev/null

rm /etc/systemd/system/network-online.target.wants/NetworkManager-wait-online.service
rm /etc/systemd/system/NetworkManager-wait-online.service
symlink /etc/systemd/system/NetworkManager-wait-online.service /dev/null

rm /etc/systemd/system/timers.target.wants/apt-daily.timer
rm /etc/systemd/system/apt-daily.timer
symlink /etc/systemd/system/apt-daily.timer /dev/null

rm /etc/systemd/system/timers.target.wants/apt-daily-upgrade.timer
rm /etc/systemd/system/apt-daily-upgrade.timer
symlink /etc/systemd/system/apt-daily-upgrade.timer /dev/null

rm /etc/systemd/system/timers.target.wants/dpkg-db-backup.timer
rm /etc/systemd/system/dpkg-db-backup.timer
symlink /etc/systemd/system/dpkg-db-backup.timer /dev/null

rm /etc/systemd/system/timers.target.wants/fstrim.timer
rm /etc/systemd/system/fstrim.timer
symlink /etc/systemd/system/fstrim.timer /dev/null

rm /etc/systemd/system/sysinit.target.wants/systemd-pstore.service
rm /etc/systemd/system/systemd-pstore.service
symlink /etc/systemd/system/systemd-pstore.service /dev/null

rm /etc/systemd/system/getty@tty2.service
symlink /etc/systemd/system/getty@tty2.service /dev/null
rm /etc/systemd/system/getty@tty3.service
symlink /etc/systemd/system/getty@tty3.service /dev/null
rm /etc/systemd/system/getty@tty4.service
symlink /etc/systemd/system/getty@tty4.service /dev/null
rm /etc/systemd/system/getty@tty5.service
symlink /etc/systemd/system/getty@tty5.service /dev/null
rm /etc/systemd/system/getty@tty6.service
symlink /etc/systemd/system/getty@tty6.service /dev/null
rm /etc/systemd/system/console-getty.service
symlink /etc/systemd/system/console-getty.service /dev/null

mkdir /etc/bluetooth
rm /etc/bluetooth/input.conf
write $WORKSPACE/os/rootfs-overlay/etc/bluetooth/input.conf /etc/bluetooth/input.conf
set_inode_field /etc/bluetooth/input.conf mode 0100644

rm /etc/bluetooth/main.conf
write $WORKSPACE/os/rootfs-overlay/etc/bluetooth/main.conf /etc/bluetooth/main.conf
set_inode_field /etc/bluetooth/main.conf mode 0100644

mkdir /etc/modules-load.d
rm /etc/modules-load.d/cafeos-wii.conf
write $WORKSPACE/os/rootfs-overlay/etc/modules-load.d/cafeos-wii.conf /etc/modules-load.d/cafeos-wii.conf
set_inode_field /etc/modules-load.d/cafeos-wii.conf mode 0100644

mkdir /etc/udev
mkdir /etc/udev/rules.d
rm /etc/udev/rules.d/51-wiimote.rules
write $WORKSPACE/os/rootfs-overlay/etc/udev/rules.d/51-wiimote.rules /etc/udev/rules.d/51-wiimote.rules
set_inode_field /etc/udev/rules.d/51-wiimote.rules mode 0100644

mkdir /etc/pipewire
mkdir /etc/pipewire/pipewire.conf.d
rm /etc/pipewire/pipewire.conf.d/99-cafeos-audio.conf
write $WORKSPACE/os/rootfs-overlay/etc/pipewire/pipewire.conf.d/99-cafeos-audio.conf /etc/pipewire/pipewire.conf.d/99-cafeos-audio.conf
set_inode_field /etc/pipewire/pipewire.conf.d/99-cafeos-audio.conf mode 0100644

mkdir /etc/wireplumber
mkdir /etc/wireplumber/wireplumber.conf.d
rm /etc/wireplumber/wireplumber.conf.d/99-cafeos-alsa.conf
write $WORKSPACE/os/rootfs-overlay/etc/wireplumber/wireplumber.conf.d/99-cafeos-alsa.conf /etc/wireplumber/wireplumber.conf.d/99-cafeos-alsa.conf
set_inode_field /etc/wireplumber/wireplumber.conf.d/99-cafeos-alsa.conf mode 0100644

rm /usr/local/bin/cafeos-session.sh
write $WORKSPACE/os/rootfs-overlay/usr/local/bin/cafeos-session.sh /usr/local/bin/cafeos-session.sh
set_inode_field /usr/local/bin/cafeos-session.sh mode 0100755

rm /usr/local/bin/cafeos-sysctl.sh
write $WORKSPACE/os/rootfs-overlay/usr/local/bin/cafeos-sysctl.sh /usr/local/bin/cafeos-sysctl.sh
set_inode_field /usr/local/bin/cafeos-sysctl.sh mode 0100755

rm /usr/local/bin/cafeos-launch-dolphin.sh
write $WORKSPACE/os/rootfs-overlay/usr/local/bin/cafeos-launch-dolphin.sh /usr/local/bin/cafeos-launch-dolphin.sh
set_inode_field /usr/local/bin/cafeos-launch-dolphin.sh mode 0100755

mkdir /usr/share/cafeos
mkdir /usr/share/cafeos/ui
mkdir /usr/share/cafeos/sfx
mkdir /usr/share/cafeos/shaders
mkdir /usr/share/vulkan
mkdir /usr/share/vulkan/icd.d

rm /usr/lib/aarch64-linux-gnu/libvulkan_virtio.so
write $WORKSPACE/os/rootfs-overlay/usr/lib/aarch64-linux-gnu/libvulkan_virtio.so /usr/lib/aarch64-linux-gnu/libvulkan_virtio.so
set_inode_field /usr/lib/aarch64-linux-gnu/libvulkan_virtio.so mode 0100644

rm /usr/share/vulkan/icd.d/virtio_icd.json
write $WORKSPACE/os/rootfs-overlay/usr/share/vulkan/icd.d/virtio_icd.json /usr/share/vulkan/icd.d/virtio_icd.json
set_inode_field /usr/share/vulkan/icd.d/virtio_icd.json mode 0100644
EOF

for png in "$WORKSPACE"/shell/assets/ui/*.png "$WORKSPACE"/shell/assets/ui/*.ttf; do
    [ -f "$png" ] || continue
    fname="$(basename "$png")"
    printf 'rm /usr/share/cafeos/ui/%s\nwrite %s /usr/share/cafeos/ui/%s\nset_inode_field /usr/share/cafeos/ui/%s mode 0100644\n' \
        "$fname" "$png" "$fname" "$fname"
done | debugfs -w "$ROOTFS_IMG" >/dev/null

for glsl in "$WORKSPACE"/os/rootfs-overlay/usr/share/cafeos/shaders/*.glsl; do
    [ -f "$glsl" ] || continue
    fname="$(basename "$glsl")"
    printf 'rm /usr/share/cafeos/shaders/%s\nwrite %s /usr/share/cafeos/shaders/%s\nset_inode_field /usr/share/cafeos/shaders/%s mode 0100644\n' \
        "$fname" "$glsl" "$fname" "$fname"
done | debugfs -w "$ROOTFS_IMG" >/dev/null

for wav in "$WORKSPACE"/shell/assets/sfx/*.wav; do
    [ -f "$wav" ] || continue
    fname="$(basename "$wav")"
    printf 'rm /usr/share/cafeos/sfx/%s\nwrite %s /usr/share/cafeos/sfx/%s\nset_inode_field /usr/share/cafeos/sfx/%s mode 0100644\n' \
        "$fname" "$wav" "$fname" "$fname"
done | debugfs -w "$ROOTFS_IMG" >/dev/null

echo "[CafeOS Sync] Verifying injected files in $ROOTFS_IMG..."
debugfs "$ROOTFS_IMG" -R "stat /usr/bin/cafeos-gpu-probe" | grep -E 'Type:|Mode:'
debugfs "$ROOTFS_IMG" -R "stat /usr/lib/libcafeos-dolphin-noesc.so" | grep -E 'Type:|Mode:'
debugfs "$ROOTFS_IMG" -R "stat /usr/local/bin/cafeos-session.sh" | grep -E 'Type:|Mode:'
debugfs "$ROOTFS_IMG" -R "stat /usr/local/bin/cafeos-launch-dolphin.sh" | grep -E 'Type:|Mode:'
debugfs "$ROOTFS_IMG" -R "stat /etc/bluetooth/input.conf" | grep -E 'Type:|Mode:'
debugfs "$ROOTFS_IMG" -R "stat /etc/bluetooth/main.conf" | grep -E 'Type:|Mode:'
debugfs "$ROOTFS_IMG" -R "stat /etc/udev/rules.d/51-wiimote.rules" | grep -E 'Type:|Mode:'
echo "[CafeOS Sync] Injection complete!"
