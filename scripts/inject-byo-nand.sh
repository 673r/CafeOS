#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=scripts/env.sh
source "$SCRIPT_DIR/env.sh"

ARCH="${ARCH:-arm64}"
OUT_DIR="$CAFEOS_ROOT/build/out/$ARCH"
ROOTFS="$OUT_DIR/rootfs.ext4"
STAGE_DIR="$CAFEOS_ROOT/build/nand_stage"

if pgrep -fl 'qemu-system|QEMULauncher' >/dev/null 2>&1; then
    echo "[CafeOS BYO-NAND] ERROR: QEMU/UTM VM appears to be running and locking rootfs.ext4:" >&2
    pgrep -fl 'qemu-system|QEMULauncher' >&2 || true
    exit 1
fi

if [ ! -f "$ROOTFS" ]; then
    echo "[CafeOS BYO-NAND] ERROR: Missing $ROOTFS" >&2
    exit 1
fi

SKIP_TEX=0
NO_WADS=0
HAS_CUSTOM_WAD=0
INSTALL_ARGS=()
for arg in "$@"; do
    case "$arg" in
        --skip-textures)
            SKIP_TEX=1
            INSTALL_ARGS+=("$arg")
            ;;
        --no-wads)
            NO_WADS=1
            ;;
        --wad)
            HAS_CUSTOM_WAD=1
            INSTALL_ARGS+=("$arg")
            ;;
        *)
            INSTALL_ARGS+=("$arg")
            ;;
    esac
done

OHBC_WAD="$CAFEOS_ROOT/games/Open Homebrew Channel (OHBC).wad"
if [ "$NO_WADS" -eq 0 ] && [ "$HAS_CUSTOM_WAD" -eq 0 ] && [ -f "$OHBC_WAD" ]; then
    INSTALL_ARGS+=(--wad "$OHBC_WAD")
fi

PY_BIN="${CAFEOS_PYTHON:-python3}"
"$PY_BIN" "$CAFEOS_ROOT/tools/install_byo_nand.py" "${INSTALL_ARGS[@]}"

"$SCRIPT_DIR/colima-up.sh"

IMAGE_TAG="cafeos-builder:${ARCH}"
PLATFORM="linux/${ARCH}"

docker run --rm --privileged \
    --platform "$PLATFORM" \
    -e "SKIP_TEX=$SKIP_TEX" \
    -v "$OUT_DIR:/out" \
    -v "$STAGE_DIR:/stage:ro" \
    "$IMAGE_TAG" \
    bash -c '
set -euo pipefail
ROOTFS=/out/rootfs.ext4
MIN_BYTES=4089446400

cur_bytes=$(stat -c%s "$ROOTFS")
if [ "$cur_bytes" -lt "$MIN_BYTES" ]; then
    echo "[CafeOS BYO-NAND] Growing rootfs.ext4 from $((cur_bytes / 1024 / 1024)) MB to 3900M..."
    truncate -s 3900M "$ROOTFS"
    e2fsck -fy "$ROOTFS" || [ $? -le 1 ]
    resize2fs "$ROOTFS"
else
    e2fsck -fy "$ROOTFS" || [ $? -le 1 ]
fi

mkdir -p /mnt/r
cleanup() {
    umount /mnt/r >/dev/null 2>&1 || true
}
trap cleanup EXIT

mount -o loop "$ROOTFS" /mnt/r

mkdir -p /mnt/r/var/lib/cafeos

rm -rf /tmp/nand_keep
mkdir -p /tmp/nand_keep
EXIST_NAND=/mnt/r/var/lib/cafeos/nand
if [ -d "$EXIST_NAND" ]; then
    if [ -f "$EXIST_NAND/shared2/sys/SYSCONF" ] && \
       [ -f "$EXIST_NAND/title/00000001/00000002/data/setting.txt" ] && \
       cmp -s "$EXIST_NAND/title/00000001/00000002/data/setting.txt" "/stage/nand/title/00000001/00000002/data/setting.txt" && \
       grep -aFq $'\xe5IPL.CD\x01' "$EXIST_NAND/shared2/sys/SYSCONF"; then
        mkdir -p /tmp/nand_keep/shared2/sys
        cp -a "$EXIST_NAND/shared2/sys/SYSCONF" /tmp/nand_keep/shared2/sys/SYSCONF
        [ -f "$EXIST_NAND/shared2/sys/flags.dat" ] && cp -a "$EXIST_NAND/shared2/sys/flags.dat" /tmp/nand_keep/shared2/sys/flags.dat
        [ -d "$EXIST_NAND/shared2/sys/net" ] && cp -a "$EXIST_NAND/shared2/sys/net" /tmp/nand_keep/shared2/sys/
    fi
    if [ -d "$EXIST_NAND/shared2/menu/FaceLib" ]; then
        mkdir -p /tmp/nand_keep/shared2/menu
        cp -a "$EXIST_NAND/shared2/menu/FaceLib" /tmp/nand_keep/shared2/menu/
    fi
    if [ -d "$EXIST_NAND/shared2/wc24" ]; then
        mkdir -p /tmp/nand_keep/shared2
        cp -a "$EXIST_NAND/shared2/wc24" /tmp/nand_keep/shared2/
    fi
    for tid_hi in 00010004 00010000; do
        if [ -d "$EXIST_NAND/title/$tid_hi" ]; then
            mkdir -p /tmp/nand_keep/title
            cp -a "$EXIST_NAND/title/$tid_hi" /tmp/nand_keep/title/
        fi
    done
fi

rm -rf /mnt/r/var/lib/cafeos/nand
mkdir -p /mnt/r/var/lib/cafeos/nand

cp -a /stage/nand/. /mnt/r/var/lib/cafeos/nand/

OLD_WII=/mnt/r/home/cafeos/.local/share/dolphin-emu/Wii
if [ -d "$OLD_WII" ]; then
    if [ -d "$OLD_WII/shared2/wc24" ]; then
        mkdir -p /mnt/r/var/lib/cafeos/nand/shared2/wc24
        cp -a "$OLD_WII/shared2/wc24/." /mnt/r/var/lib/cafeos/nand/shared2/wc24/
    fi
    for tid_hi in 00010004 00010000; do
        if [ -d "$OLD_WII/title/$tid_hi" ]; then
            mkdir -p "/mnt/r/var/lib/cafeos/nand/title/$tid_hi"
            cp -a "$OLD_WII/title/$tid_hi/." "/mnt/r/var/lib/cafeos/nand/title/$tid_hi/"
        fi
    done
fi

if [ -d /tmp/nand_keep/shared2 ] || [ -d /tmp/nand_keep/title ]; then
    cp -a /tmp/nand_keep/. /mnt/r/var/lib/cafeos/nand/
fi
rm -rf /tmp/nand_keep

TEX_DST=/mnt/r/var/lib/cafeos/textures/0000000100000002
existing_tex=0
if [ -d "$TEX_DST" ]; then
    existing_tex=$(find "$TEX_DST" -type f -name "*.png" 2>/dev/null | wc -l)
fi
if [ "$SKIP_TEX" -eq 1 ] && [ "$existing_tex" -gt 0 ]; then
    echo "[CafeOS BYO-NAND] Preserving existing $existing_tex HD textures (--skip-textures)"
elif [ -d /stage/textures/0000000100000002 ]; then
    rm -rf "$TEX_DST"
    mkdir -p "$TEX_DST"
    cp -a /stage/textures/0000000100000002/. "$TEX_DST/"
fi

chown -R 1000:1000 /mnt/r/var/lib/cafeos/nand /mnt/r/var/lib/cafeos/textures

echo "=== Verification inside rootfs.ext4 ==="
df -h /mnt/r
ls -lh /mnt/r/var/lib/cafeos/nand/title/00000001/00000002/content/title.tmd \
       /mnt/r/var/lib/cafeos/nand/title/00000001/00000002/data/setting.txt \
       /mnt/r/var/lib/cafeos/nand/sys/uid.sys \
       /mnt/r/var/lib/cafeos/nand/shared1/content.map \
       /mnt/r/var/lib/cafeos/nand/shared2/sys/SYSCONF || true
tex_cnt=$(find /mnt/r/var/lib/cafeos/textures/0000000100000002 -type f -name "*.png" | wc -l)
echo "Injected texture PNG count: $tex_cnt"
'
