#!/usr/bin/env bash
set -u

export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/tmp/cafeos-runtime-$(id -u)}"
mkdir -p "$XDG_RUNTIME_DIR"
chmod 0700 "$XDG_RUNTIME_DIR"

export SDL_VIDEODRIVER=wayland
export QT_QPA_PLATFORM=wayland
export MOZ_ENABLE_WAYLAND=1

# Detect QEMU virtio-gpu and select safe software/pixman rendering
if [ -d /sys/bus/virtio/drivers/virtio_gpu ] || \
   grep -qil "virtio" /sys/class/drm/*/device/uevent /sys/class/drm/*/device/*/uevent 2>/dev/null; then
    export WLR_RENDERER=pixman
    export WLR_NO_HARDWARE_CURSORS=1
    export WLR_LIBINPUT_NO_DEVICES=1
    export SDL_RENDER_DRIVER=software
fi

# Start PipeWire audio stack only if user systemd hasn't already created pipewire-0
if [ ! -S "$XDG_RUNTIME_DIR/pipewire-0" ] && command -v pipewire >/dev/null 2>&1 && ! pgrep -u "$(id -u)" -x pipewire >/dev/null 2>&1; then
    pipewire >/dev/null 2>&1 &
    sleep 0.2
    if command -v wireplumber >/dev/null 2>&1; then
        wireplumber >/dev/null 2>&1 &
    fi
fi

# Launch Wayland kiosk compositor directly into CafeOS Wii Shell
exec cage -s -- /usr/bin/cafeos-shell
