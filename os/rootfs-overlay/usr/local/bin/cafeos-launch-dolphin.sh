#!/usr/bin/env bash
set -u

MODE="${1:-game}"
TARGET="${2:-}"
WIDESCREEN="${3:-1}"
LOG_FILE="/tmp/cafeos-dolphin.log"

if [ -z "$TARGET" ]; then
    echo "Usage: $0 <game|nand> <path> [widescreen_0_or_1]" >&2
    exit 2
fi

export HOME="${HOME:-/home/cafeos}"
CFG_DIR="$HOME/.config/dolphin-emu"
USER_DIR="$HOME/.local/share/dolphin-emu"
mkdir -p "$CFG_DIR" "$USER_DIR/Wii" "$USER_DIR/GC" "$USER_DIR/StateSaves"

# Force X11/XWayland for Qt/X11 since qt6-wayland is not installed in appliance rootfs
export QT_QPA_PLATFORM=xcb
export DISPLAY="${DISPLAY:-:0}"
export SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD=0

IS_QEMU_VIRTIO=0
if [ -d /sys/bus/virtio/drivers/virtio_gpu ] || \
   grep -qil "virtio" /sys/class/drm/*/device/uevent /sys/class/drm/*/device/*/uevent 2>/dev/null; then
    IS_QEMU_VIRTIO=1
    export LIBGL_ALWAYS_SOFTWARE=1
    export GALLIUM_DRIVER=llvmpipe
    export MESA_GL_VERSION_OVERRIDE=4.5
    export MESA_GLSL_VERSION_OVERRIDE=450
    export LP_NUM_THREADS=4
fi

ARCH="$(uname -m)"
if [ "$ARCH" = "aarch64" ] || [ "$ARCH" = "arm64" ]; then
    CPU_CORE=4   # JITARM64
else
    CPU_CORE=1   # JIT64
fi

if [ "$WIDESCREEN" = "1" ]; then
    ASPECT=1     # Force 16:9
else
    ASPECT=2     # Force 4:3
fi

if [ "$IS_QEMU_VIRTIO" -eq 1 ]; then
    IR_SCALE=1
else
    IR_SCALE=2
fi

cat > "$CFG_DIR/Dolphin.ini" <<EOF
[Core]
CPUCore = $CPU_CORE
CPUThread = True
SyncGPU = False
SyncOnSkipIdle = True
MMU = False
EnableCheats = False
DSPHLE = True
GFXBackend = OGL
FastDiscSpeed = False
WiiSDCard = True
AudioStretch = True
AudioStretchMaxLatency = 120
AudioLatency = 40
SelectedLanguage = 0
OverclockEnable = False

[Display]
Fullscreen = True
FullscreenDisplayRes = 1280x720
RenderToMain = True
DisableScreenSaver = True
KeepWindowOnTop = True

[Interface]
ConfirmStop = False
UsePanicHandlers = False
OnScreenDisplayMessages = True
HideCursor = False
PauseOnFocusLost = False

[DSP]
Backend = Cubeb
EnableJIT = True

[Analytics]
Enabled = False
PermissionAsked = True

[General]
ShowLag = False
EOF

cat > "$CFG_DIR/GFX.ini" <<EOF
[Settings]
AspectRatio = $ASPECT
WaitForShadersBeforeStarting = False
ShaderCompilationMode = 2
BackendMultithreading = True
ShowFPS = False
InternalResolution = $IR_SCALE
VSync = False

[Hacks]
EFBEmulateFormatChanges = False
SkipEFBCopyToRam = True
FastDepthCalc = True
SkipDuplicateXFBs = True
ImmediateXFBEnable = True
BBoxEnable = False
EOF

cat > "$CFG_DIR/Logger.ini" <<'EOF'
[Options]
Verbosity = 3
WriteToConsole = True
WriteToFile = False
WriteToWindow = False

[Logs]
BOOT = True
COMMON = True
DVD_INTERFACE = True
IOS = True
IOS_ES = True
IOS_FS = True
EOF

# Remove corrupt all-zero rksys.dat (e.g. left behind by out-of-space / aborted write)
for rksys in "$USER_DIR"/Wii/title/00010004/*/data/rksys.dat; do
    [ -f "$rksys" ] || continue
    magic="$(head -c 4 "$rksys" 2>/dev/null || true)"
    if [ "$magic" != "RKSD" ]; then
        rm -f "$rksys" "$(dirname "$rksys")/banner.bin"
        echo "CAFEOS_DOLPHIN_CLEANED_CORRUPT_SAVE=$rksys" >&2
    fi
done

cat > "$CFG_DIR/WiimoteNew.ini" <<'EOF'
[Wiimote1]
Source = 1
Device = XInput2/0/Virtual core keyboard
Buttons/A = `XInput2/0/Virtual core pointer:Click 1` | `Return`
Buttons/B = `XInput2/0/Virtual core pointer:Click 3` | `z`
Buttons/1 = `1`
Buttons/2 = `2`
Buttons/- = `BackSpace`
Buttons/+ = `equal`
Buttons/Home = `F2`
D-Pad/Up = `Up`
D-Pad/Down = `Down`
D-Pad/Left = `Left`
D-Pad/Right = `Right`
IR/Up = `XInput2/0/Virtual core pointer:Cursor Y-`
IR/Down = `XInput2/0/Virtual core pointer:Cursor Y+`
IR/Left = `XInput2/0/Virtual core pointer:Cursor X-`
IR/Right = `XInput2/0/Virtual core pointer:Cursor X+`
Shake/X = `space`
Shake/Y = `space`
Shake/Z = `space`
Nunchuk/Buttons/C = `c`
Nunchuk/Buttons/Z = `Shift_L`
Nunchuk/Stick/Up = `w`
Nunchuk/Stick/Down = `s`
Nunchuk/Stick/Left = `a`
Nunchuk/Stick/Right = `d`

[Wiimote2]
Source = 0
[Wiimote3]
Source = 0
[Wiimote4]
Source = 0
EOF

cat > "$CFG_DIR/GCPadNew.ini" <<'EOF'
[GCPad1]
Device = XInput2/0/Virtual core keyboard
Buttons/A = `x`
Buttons/B = `z`
Buttons/X = `s`
Buttons/Y = `a`
Buttons/Z = `d`
Buttons/Start = `Return`
Main Stick/Up = `Up`
Main Stick/Down = `Down`
Main Stick/Left = `Left`
Main Stick/Right = `Right`
Triggers/L = `q`
Triggers/R = `w`
D-Pad/Up = `t`
D-Pad/Down = `g`
D-Pad/Left = `f`
D-Pad/Right = `h`
EOF

cat > "$CFG_DIR/Hotkeys.ini" <<'EOF'
[Hotkeys1]
Device = XInput2/0/Virtual core keyboard
General/Toggle Pause = `p`
EOF

NOGUI_BIN=""
for b in /usr/games/dolphin-emu-nogui /usr/bin/dolphin-emu-nogui; do
    if [ -x "$b" ]; then
        NOGUI_BIN="$b"
        break
    fi
done

GUI_BIN=""
for b in /usr/games/dolphin-emu /usr/bin/dolphin-emu; do
    if [ -x "$b" ]; then
        GUI_BIN="$b"
        break
    fi
done

echo "CAFEOS_DOLPHIN_START mode=$MODE target=$TARGET qemu=$IS_QEMU_VIRTIO display=$DISPLAY wayland=${WAYLAND_DISPLAY:-<unset>}" | tee "$LOG_FILE" >&2

if [ "$MODE" = "nand" ]; then
    if [ -n "$NOGUI_BIN" ]; then
        "$NOGUI_BIN" -p x11 -u "$TARGET" -n 0000000100000002 >>"$LOG_FILE" 2>&1
    else
        "$GUI_BIN" -b -u "$TARGET" >>"$LOG_FILE" 2>&1
    fi
else
    if [ -n "$NOGUI_BIN" ]; then
        "$NOGUI_BIN" -p x11 -e "$TARGET" >>"$LOG_FILE" 2>&1
    else
        "$GUI_BIN" -b -e "$TARGET" >>"$LOG_FILE" 2>&1
    fi
fi
rc=$?
echo "CAFEOS_DOLPHIN_EXIT rc=$rc" | tee -a "$LOG_FILE" >&2
grep -E 'IOS_FS|IOS_ES|NAND|rksys|Error|Failed|Warning' "$LOG_FILE" | tail -n 30 >&2 || true
if [ "$rc" -ne 0 ]; then
    tail -n 40 "$LOG_FILE" >&2 || true
fi
exit "$rc"
