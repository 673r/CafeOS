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
gcc -O2 -Wall -Wextra -shared -fPIC -o "$WORKSPACE/os/tools/build/libcafeos-dolphin-noesc.so" "$WORKSPACE/os/tools/cafeos-dolphin-noesc.c" -ldl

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
write $WORKSPACE/os/rootfs-overlay/etc/systemd/system/cafe-iosd.service /etc/systemd/system/cafe-iosd.service
set_inode_field /etc/systemd/system/cafe-iosd.service mode 0100644

rm /etc/systemd/system/multi-user.target.wants/cafe-iosd.service
symlink /etc/systemd/system/multi-user.target.wants/cafe-iosd.service /etc/systemd/system/cafe-iosd.service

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
debugfs "$ROOTFS_IMG" -R "stat /usr/bin/cafe-iosd" | grep -E 'Type:|Mode:'
debugfs "$ROOTFS_IMG" -R "stat /usr/bin/cafeos-shell" | grep -E 'Type:|Mode:'
debugfs "$ROOTFS_IMG" -R "stat /usr/lib/libcafeos-dolphin-noesc.so" | grep -E 'Type:|Mode:'
debugfs "$ROOTFS_IMG" -R "stat /usr/lib/aarch64-linux-gnu/libvulkan_virtio.so" | grep -E 'Type:|Mode:'
debugfs "$ROOTFS_IMG" -R "stat /usr/share/vulkan/icd.d/virtio_icd.json" | grep -E 'Type:|Mode:'
echo "[CafeOS Sync] Injection complete!"
