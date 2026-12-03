#!/usr/bin/env bash
set -u

export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/tmp/cafeos-runtime-$(id -u)}"
mkdir -p "$XDG_RUNTIME_DIR"
chmod 0700 "$XDG_RUNTIME_DIR"

export SDL_VIDEODRIVER=wayland
export QT_QPA_PLATFORM=xcb
export MOZ_ENABLE_WAYLAND=1

# Probe GPU mode: virgl3d (hardware VirGL/Metal), virtio2d (llvmpipe/pixman), or native
GPU_PROBE_META=""
if [ -x /usr/bin/cafeos-gpu-probe ]; then
    GPU_MODE="$(/usr/bin/cafeos-gpu-probe --verbose 2>/tmp/cafeos-gpu-probe.log || true)"
    GPU_PROBE_META="$(cat /tmp/cafeos-gpu-probe.log 2>/dev/null || true)"
else
    GPU_MODE="virtio2d"
fi
GPU_MODE="${GPU_MODE:-virtio2d}"
echo "CAFEOS_GPU_MODE=$GPU_MODE ${GPU_PROBE_META}" >&2

case "$GPU_MODE" in
    virgl3d)
        unset WLR_RENDERER SDL_RENDER_DRIVER LIBGL_ALWAYS_SOFTWARE GALLIUM_DRIVER
        export WLR_NO_HARDWARE_CURSORS=1
        export WLR_LIBINPUT_NO_DEVICES=1
        export MESA_SHADER_CACHE_DISABLE=false
        ;;
    virtio2d)
        export WLR_RENDERER=pixman
        export WLR_NO_HARDWARE_CURSORS=1
        export WLR_LIBINPUT_NO_DEVICES=1
        export SDL_RENDER_DRIVER=software
        ;;
    *)
        unset WLR_RENDERER SDL_RENDER_DRIVER LIBGL_ALWAYS_SOFTWARE GALLIUM_DRIVER
        ;;
esac

# Best-effort Bluetooth power-on when real Bluetooth adapter hardware is present
if compgen -G "/sys/class/bluetooth/hci*" >/dev/null 2>&1 && command -v bluetoothctl >/dev/null 2>&1; then
    (
        timeout 1 bluetoothctl power on </dev/null >/dev/null 2>&1 || true
    ) &
fi

# Start PipeWire audio stack only if user systemd hasn't already created pipewire-0
if [ ! -S "$XDG_RUNTIME_DIR/pipewire-0" ] && command -v pipewire >/dev/null 2>&1 && ! pgrep -u "$(id -u)" -x pipewire >/dev/null 2>&1; then
    pipewire >/dev/null 2>&1 &
    sleep 0.2
    if command -v wireplumber >/dev/null 2>&1; then
        wireplumber >/dev/null 2>&1 &
    fi
fi

# Pure Wii NAND Appliance mode: boot straight into the genuine Wii System Menu
NAND_DIR="/var/lib/cafeos/nand"
if [ ! -f /etc/cafeos/use-legacy-shell ] && \
   [ -f "$NAND_DIR/title/00000001/00000002/content/title.tmd" ] && \
   [ -f "$NAND_DIR/sys/uid.sys" ]; then
    echo "CAFEOS_PURE_NAND_BOOT=1" >&2
    exec cage -s -- /usr/local/bin/cafeos-launch-dolphin.sh nand "$NAND_DIR" 1 1
fi

# Fallback to legacy CafeOS Wii Shell when no NAND is installed yet
exec cage -s -- /usr/bin/cafeos-shell
