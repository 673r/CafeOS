#!/usr/bin/env bash
set -u

MODE="${1:-game}"
TARGET="${2:-}"
WIDESCREEN="${3:-1}"
UPSCALER="${4:-1}"
LOG_FILE="/tmp/cafeos-dolphin.log"

if [ -z "$TARGET" ]; then
    echo "Usage: $0 <game|nand> <path> [widescreen_0_or_1] [upscaler_0_1_2]" >&2
    exit 2
fi

export HOME="${HOME:-/home/cafeos}"
CFG_DIR="$HOME/.config/dolphin-emu"
USER_DIR="$HOME/.local/share/dolphin-emu"
mkdir -p "$CFG_DIR" "$USER_DIR/GC" "$USER_DIR/StateSaves" "$USER_DIR/Shaders"
if [ -d /usr/share/cafeos/shaders ]; then
    cp -f /usr/share/cafeos/shaders/*.glsl "$USER_DIR/Shaders/" 2>/dev/null || true
fi

# Force X11/XWayland for Qt/X11 since qt6-wayland is not installed in appliance rootfs
export QT_QPA_PLATFORM=xcb
export DISPLAY="${DISPLAY:-:0}"
export SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD=0

if [ -x /usr/bin/cafeos-gpu-probe ]; then
    GPU_MODE="$(/usr/bin/cafeos-gpu-probe 2>/dev/null || true)"
else
    GPU_MODE="virtio2d"
fi
GPU_MODE="${GPU_MODE:-virtio2d}"

GFX_BACKEND="OGL"
SHADER_MODE=0
WAIT_SHADERS=False
OC_ENABLE=False
OC_RATE="1.0"
USE_RMC_EFB_HACKS=1
PREFER_GLES=False
BACKEND_MT=True

if [ "$GPU_MODE" = "virgl3d" ]; then
    unset LIBGL_ALWAYS_SOFTWARE GALLIUM_DRIVER MESA_GL_VERSION_OVERRIDE MESA_GLSL_VERSION_OVERRIDE LP_NUM_THREADS MESA_NO_ERROR
    export MESA_SHADER_CACHE_DISABLE=false
    export MESA_DISK_CACHE_SINGLE_FILE=1
    export vblank_mode=0
    if [ -f /usr/share/vulkan/icd.d/virtio_icd.json ]; then
        GFX_BACKEND="Vulkan"
        export VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/virtio_icd.json
        export VK_DRIVER_FILES=/usr/share/vulkan/icd.d/virtio_icd.json
        PREFER_GLES=False
        BACKEND_MT=True
        SHADER_MODE=2
        WAIT_SHADERS=True
    else
        GFX_BACKEND="OGL"
        PREFER_GLES=True
        BACKEND_MT=False
        SHADER_MODE=3
        WAIT_SHADERS=False
    fi
    ANISO=4
    case "$UPSCALER" in
        0)
            IR_SCALE=1
            POST_SHADER=""
            RESAMPLE=0
            ;;
        2)
            IR_SCALE=3
            POST_SHADER="CafeScale_Ultra"
            RESAMPLE=0
            ;;
        *)
            IR_SCALE=2
            POST_SHADER="CafeScale_CAS"
            RESAMPLE=0
            ;;
    esac
elif [ "$GPU_MODE" = "virtio2d" ]; then
    SHADER_MODE=0
    VCPUS="$(nproc 2>/dev/null || echo 4)"
    LP_THREADS=$((VCPUS >= 8 ? 6 : (VCPUS >= 6 ? 4 : 3)))
    export LIBGL_ALWAYS_SOFTWARE=1
    export GALLIUM_DRIVER=llvmpipe
    export MESA_GL_VERSION_OVERRIDE=4.5
    export MESA_GLSL_VERSION_OVERRIDE=450
    export MESA_NO_ERROR=1
    export MESA_SHADER_CACHE_DISABLE=false
    export LP_NUM_THREADS="$LP_THREADS"
    IR_SCALE=1
    ANISO=0
    POST_SHADER=""
    RESAMPLE=0
else
    unset LIBGL_ALWAYS_SOFTWARE GALLIUM_DRIVER MESA_GL_VERSION_OVERRIDE MESA_GLSL_VERSION_OVERRIDE LP_NUM_THREADS
    SHADER_MODE=2
    ANISO=4
    USE_RMC_EFB_HACKS=0
    case "$UPSCALER" in
        0)
            IR_SCALE=1
            POST_SHADER=""
            RESAMPLE=0
            ;;
        2)
            IR_SCALE=3
            POST_SHADER="CafeScale_Ultra"
            RESAMPLE=4
            ;;
        *)
            IR_SCALE=2
            POST_SHADER="CafeScale_CAS"
            RESAMPLE=4
            ;;
    esac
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

SI_DEV0=0
if [ "$MODE" != "nand" ] && [ -f "$TARGET" ]; then
    case "$(printf '%s' "$TARGET" | tr '[:upper:]' '[:lower:]')" in
        *.gcm|*.ciso)
            SI_DEV0=6
            ;;
        *.iso)
            gc_magic="$(od -An -tx1 -j 28 -N 4 "$TARGET" 2>/dev/null | tr -d ' \n')"
            if [ "$gc_magic" = "c2339f3d" ]; then
                SI_DEV0=6
            fi
            ;;
    esac
fi

write_dolphin_configs() {
    local backend="$1"
    local prefer_gles="$2"
    local backend_mt="$3"
    local shader_mode="$4"
    local wait_shaders="$5"
    local ir_scale="$6"
    local aniso="$7"
    local post_shader="$8"
    local resample="$9"
    local verbose_log="${10:-0}"

    cat > "$CFG_DIR/Dolphin.ini" <<EOF
[Core]
CPUCore = $CPU_CORE
CPUThread = True
DSPThread = True
Fastmem = True
FastmemArena = True
JITFollowBranch = True
SyncGPU = False
SyncOnSkipIdle = True
MMU = False
EnableCheats = False
DSPHLE = True
GFXBackend = $backend
FastDiscSpeed = True
WiiSDCard = True
AudioStretch = True
AudioStretchMaxLatency = 80
AudioLatency = 20
SelectedLanguage = 0
OverclockEnable = $OC_ENABLE
Overclock = $OC_RATE
SIDevice0 = $SI_DEV0

[Display]
Fullscreen = True
FullscreenDisplayRes = Auto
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
WaitForShadersBeforeStarting = $wait_shaders
ShaderCompilationMode = $shader_mode
BackendMultithreading = $backend_mt
PreferGLES = $prefer_gles
ShowFPS = True
ShowVPS = True
ShowSpeed = True
InternalResolution = $ir_scale
MSAA = 0
SSAA = False
EnablePixelLighting = False
FastDepthCalc = True
EnableGPUTextureDecoding = False
SafeTextureCacheColorSamples = 128
VSync = False

[Enhancements]
MaxAnisotropy = $aniso
DisableCopyFilter = True
ArbitraryMipmapDetection = False
ForceTrueColor = False
OutputResampling = $resample
PostProcessingShader = $post_shader

[Hacks]
EFBAccessEnable = False
EFBAccessDeferInvalidation = True
EFBEmulateFormatChanges = False
EFBToTextureEnable = True
XFBToTextureEnable = True
ForceProgressive = True
DeferEFBCopies = True
SkipDuplicateXFBs = True
ImmediateXFBEnable = True
BBoxEnable = False
VertexRounding = False
EOF

    if [ "$verbose_log" -eq 1 ]; then
        cat > "$CFG_DIR/Logger.ini" <<'EOF'
[Options]
Verbosity = 2
WriteToConsole = True
WriteToFile = False
WriteToWindow = False

[Logs]
VIDEO = True
HOST_GPU = True
EOF
    else
        cat > "$CFG_DIR/Logger.ini" <<'EOF'
[Options]
Verbosity = 1
WriteToConsole = False
WriteToFile = False
WriteToWindow = False

[Logs]
VIDEO = False
HOST_GPU = False
EOF
    fi
}

mkdir -p "$USER_DIR/GameSettings"
if [ "$USE_RMC_EFB_HACKS" -eq 1 ]; then
    for gid in RMC RMCE01 RMCP01 RMCJ01 RMCK01; do
        cat > "$USER_DIR/GameSettings/${gid}.ini" <<'EOF'
[Video_Hacks]
EFBEmulateFormatChanges = False
EFBAccessEnable = False
EFBToTextureEnable = True
XFBToTextureEnable = True
DeferEFBCopies = True
EOF
    done
else
    for gid in RMC RMCE01 RMCP01 RMCJ01 RMCK01; do
        rm -f "$USER_DIR/GameSettings/${gid}.ini"
    done
fi

# Remove corrupt all-zero rksys.dat (e.g. left behind by out-of-space / aborted write)
for rksys in "$USER_DIR"/Wii/title/00010004/*/data/rksys.dat; do
    [ -f "$rksys" ] || continue
    magic="$(head -c 4 "$rksys" 2>/dev/null || true)"
    if [ "$magic" != "RKSD" ]; then
        rm -f "$rksys" "$(dirname "$rksys")/banner.bin" "$USER_DIR/Wii/fst.bin"
        echo "CAFEOS_DOLPHIN_CLEANED_CORRUPT_SAVE=$rksys" >&2
    fi
done

PAD_DEV=""
if [ -x /usr/bin/cafeos-pad-probe ]; then
    PAD_DEV="$(/usr/bin/cafeos-pad-probe 2>/dev/null || true)"
fi

if [ -n "$PAD_DEV" ]; then
cat > "$CFG_DIR/WiimoteNew.ini" <<EOF
[Wiimote1]
Source = 1
Extension = Nunchuk
Device = $PAD_DEV
Buttons/A = \`Button S\` | \`XInput2/0/Virtual core pointer:Click 1\` | \`XInput2/0/Virtual core keyboard:Return\` | \`XInput2/0/Virtual core keyboard:X\`
Buttons/B = \`Button E\` | \`Trigger R\` | \`XInput2/0/Virtual core pointer:Click 3\` | \`XInput2/0/Virtual core keyboard:Z\`
Buttons/1 = \`Button W\` | \`XInput2/0/Virtual core keyboard:1\`
Buttons/2 = \`Button N\` | \`XInput2/0/Virtual core keyboard:2\`
Buttons/- = \`Back\` | \`XInput2/0/Virtual core keyboard:BackSpace\` | \`XInput2/0/Virtual core keyboard:minus\`
Buttons/+ = \`Start\` | \`XInput2/0/Virtual core keyboard:Escape\` | \`XInput2/0/Virtual core keyboard:equal\`
Buttons/Home = \`XInput2/0/Virtual core keyboard:F2\`
D-Pad/Up = \`Pad N\` | \`XInput2/0/Virtual core keyboard:Up\`
D-Pad/Down = \`Pad S\` | \`XInput2/0/Virtual core keyboard:Down\`
D-Pad/Left = \`Pad W\` | \`XInput2/0/Virtual core keyboard:Left\`
D-Pad/Right = \`Pad E\` | \`XInput2/0/Virtual core keyboard:Right\`
IR/Up = \`Right Y-\` | \`XInput2/0/Virtual core pointer:Cursor Y-\`
IR/Down = \`Right Y+\` | \`XInput2/0/Virtual core pointer:Cursor Y+\`
IR/Left = \`Right X-\` | \`XInput2/0/Virtual core pointer:Cursor X-\`
IR/Right = \`Right X+\` | \`XInput2/0/Virtual core pointer:Cursor X+\`
IR/Auto-Hide = True
Shake/X = \`Thumb L\` | \`XInput2/0/Virtual core keyboard:space\`
Shake/Y = \`Thumb L\` | \`XInput2/0/Virtual core keyboard:space\`
Shake/Z = \`Thumb L\` | \`XInput2/0/Virtual core keyboard:space\`
Nunchuk/Buttons/C = \`Shoulder R\` | \`Shoulder L\` | \`XInput2/0/Virtual core keyboard:C\`
Nunchuk/Buttons/Z = \`Trigger L\` | \`XInput2/0/Virtual core keyboard:Shift_L\`
Nunchuk/Stick/Up = \`Left Y-\` | \`XInput2/0/Virtual core keyboard:W\` | \`XInput2/0/Virtual core keyboard:Up\`
Nunchuk/Stick/Down = \`Left Y+\` | \`XInput2/0/Virtual core keyboard:S\` | \`XInput2/0/Virtual core keyboard:Down\`
Nunchuk/Stick/Left = \`Left X-\` | \`XInput2/0/Virtual core keyboard:A\` | \`XInput2/0/Virtual core keyboard:Left\`
Nunchuk/Stick/Right = \`Left X+\` | \`XInput2/0/Virtual core keyboard:D\` | \`XInput2/0/Virtual core keyboard:Right\`

[Wiimote2]
Source = 0
[Wiimote3]
Source = 0
[Wiimote4]
Source = 0
EOF

cat > "$CFG_DIR/GCPadNew.ini" <<EOF
[GCPad1]
Device = $PAD_DEV
Buttons/A = \`Button S\` | \`XInput2/0/Virtual core keyboard:X\` | \`XInput2/0/Virtual core keyboard:Return\`
Buttons/B = \`Button E\` | \`XInput2/0/Virtual core keyboard:Z\` | \`XInput2/0/Virtual core keyboard:BackSpace\`
Buttons/X = \`Button W\` | \`XInput2/0/Virtual core keyboard:E\`
Buttons/Y = \`Button N\` | \`XInput2/0/Virtual core keyboard:Q\`
Buttons/Z = \`Shoulder R\` | \`XInput2/0/Virtual core keyboard:C\`
Buttons/Start = \`Start\` | \`XInput2/0/Virtual core keyboard:Escape\`
Main Stick/Up = \`Left Y-\` | \`XInput2/0/Virtual core keyboard:W\` | \`XInput2/0/Virtual core keyboard:Up\`
Main Stick/Down = \`Left Y+\` | \`XInput2/0/Virtual core keyboard:S\` | \`XInput2/0/Virtual core keyboard:Down\`
Main Stick/Left = \`Left X-\` | \`XInput2/0/Virtual core keyboard:A\` | \`XInput2/0/Virtual core keyboard:Left\`
Main Stick/Right = \`Left X+\` | \`XInput2/0/Virtual core keyboard:D\` | \`XInput2/0/Virtual core keyboard:Right\`
C-Stick/Up = \`Right Y-\` | \`XInput2/0/Virtual core keyboard:I\`
C-Stick/Down = \`Right Y+\` | \`XInput2/0/Virtual core keyboard:K\`
C-Stick/Left = \`Right X-\` | \`XInput2/0/Virtual core keyboard:J\`
C-Stick/Right = \`Right X+\` | \`XInput2/0/Virtual core keyboard:L\`
Triggers/L = \`Trigger L\` | \`XInput2/0/Virtual core keyboard:Shift_L\`
Triggers/R = \`Trigger R\` | \`XInput2/0/Virtual core keyboard:V\`
D-Pad/Up = \`Pad N\` | \`XInput2/0/Virtual core keyboard:T\`
D-Pad/Down = \`Pad S\` | \`XInput2/0/Virtual core keyboard:G\`
D-Pad/Left = \`Pad W\` | \`XInput2/0/Virtual core keyboard:F\`
D-Pad/Right = \`Pad E\` | \`XInput2/0/Virtual core keyboard:H\`
EOF
else
cat > "$CFG_DIR/WiimoteNew.ini" <<'EOF'
[Wiimote1]
Source = 1
Extension = Nunchuk
Device = XInput2/0/Virtual core keyboard
Buttons/A = `XInput2/0/Virtual core pointer:Click 1` | `Return` | `X`
Buttons/B = `XInput2/0/Virtual core pointer:Click 3` | `Z`
Buttons/1 = `1`
Buttons/2 = `2`
Buttons/- = `BackSpace` | `minus`
Buttons/+ = `Escape` | `equal`
Buttons/Home = `F2`
D-Pad/Up = `Up`
D-Pad/Down = `Down`
D-Pad/Left = `Left`
D-Pad/Right = `Right`
IR/Up = `XInput2/0/Virtual core pointer:Cursor Y-`
IR/Down = `XInput2/0/Virtual core pointer:Cursor Y+`
IR/Left = `XInput2/0/Virtual core pointer:Cursor X-`
IR/Right = `XInput2/0/Virtual core pointer:Cursor X+`
IR/Auto-Hide = True
Shake/X = `space`
Shake/Y = `space`
Shake/Z = `space`
Nunchuk/Buttons/C = `C`
Nunchuk/Buttons/Z = `Shift_L`
Nunchuk/Stick/Up = `W` | `Up`
Nunchuk/Stick/Down = `S` | `Down`
Nunchuk/Stick/Left = `A` | `Left`
Nunchuk/Stick/Right = `D` | `Right`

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
Buttons/A = `X` | `Return`
Buttons/B = `Z` | `BackSpace`
Buttons/X = `E`
Buttons/Y = `Q`
Buttons/Z = `C`
Buttons/Start = `Escape`
Main Stick/Up = `W` | `Up`
Main Stick/Down = `S` | `Down`
Main Stick/Left = `A` | `Left`
Main Stick/Right = `D` | `Right`
C-Stick/Up = `I`
C-Stick/Down = `K`
C-Stick/Left = `J`
C-Stick/Right = `L`
Triggers/L = `Shift_L`
Triggers/R = `V`
D-Pad/Up = `T`
D-Pad/Down = `G`
D-Pad/Left = `F`
D-Pad/Right = `H`
EOF
fi

cat > "$CFG_DIR/Hotkeys.ini" <<'EOF'
[Hotkeys1]
Device = XInput2/0/Virtual core keyboard
General/Toggle Pause = `P`
General/Stop =
General/Exit =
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

run_dolphin_attempt() {
    local backend="$1"
    local prefer_gles="$2"
    local backend_mt="$3"
    local shader_mode="$4"
    local wait_shaders="$5"
    local ir_scale="$6"
    local aniso="$7"
    local post_shader="$8"
    local resample="$9"
    local verbose_log="${10:-0}"

    write_dolphin_configs "$backend" "$prefer_gles" "$backend_mt" "$shader_mode" \
                          "$wait_shaders" "$ir_scale" "$aniso" "$post_shader" "$resample" "$verbose_log"

    echo "CAFEOS_DOLPHIN_START mode=$MODE target=$TARGET gpu=$GPU_MODE backend=$backend gles=$prefer_gles mt=$backend_mt ir=$ir_scale shader=${post_shader:-none} oc=$OC_ENABLE pad=${PAD_DEV:-none} display=$DISPLAY wayland=${WAYLAND_DISPLAY:-<unset>}" | tee -a "$LOG_FILE" >&2

    local noesc_pre=""
    if [ -f /usr/lib/libcafeos-dolphin-noesc.so ]; then
        noesc_pre="/usr/lib/libcafeos-dolphin-noesc.so"
    fi

    if [ "$MODE" = "nand" ]; then
        if [ -n "$NOGUI_BIN" ]; then
            if [ -n "$noesc_pre" ]; then
                env LD_PRELOAD="$noesc_pre" "$NOGUI_BIN" -p x11 -u "$TARGET" -n 0000000100000002 >>"$LOG_FILE" 2>&1
            else
                "$NOGUI_BIN" -p x11 -u "$TARGET" -n 0000000100000002 >>"$LOG_FILE" 2>&1
            fi
        else
            "$GUI_BIN" -b -u "$TARGET" >>"$LOG_FILE" 2>&1
        fi
    else
        if [ -n "$NOGUI_BIN" ]; then
            if [ -n "$noesc_pre" ]; then
                env LD_PRELOAD="$noesc_pre" "$NOGUI_BIN" -p x11 -e "$TARGET" >>"$LOG_FILE" 2>&1
            else
                "$NOGUI_BIN" -p x11 -e "$TARGET" >>"$LOG_FILE" 2>&1
            fi
        else
            "$GUI_BIN" -b -e "$TARGET" >>"$LOG_FILE" 2>&1
        fi
    fi
    return $?
}

: > "$LOG_FILE"
t0=$SECONDS
run_dolphin_attempt "$GFX_BACKEND" "$PREFER_GLES" "$BACKEND_MT" "$SHADER_MODE" \
                    "$WAIT_SHADERS" "$IR_SCALE" "$ANISO" "$POST_SHADER" "$RESAMPLE" 0
rc=$?
elapsed=$((SECONDS - t0))

is_crash=0
case "$rc" in
    132|134|135|136|139) is_crash=1 ;;
esac
if [ "$GFX_BACKEND" = "Vulkan" ] && [ "$rc" -ne 0 ] && [ "$rc" -ne 137 ] && [ "$rc" -ne 143 ] && [ "$elapsed" -le 20 ]; then
    is_crash=1
fi

if [ "$is_crash" -eq 1 ] && [ "$GPU_MODE" = "virgl3d" ] && [ "$elapsed" -le 20 ]; then
    echo "CAFEOS_DOLPHIN_CRASH_FALLBACK prev_rc=$rc prev_backend=$GFX_BACKEND elapsed=${elapsed}s -> OGL safe mode" | tee -a "$LOG_FILE" >&2
    run_dolphin_attempt "OGL" "True" "False" "0" "False" "1" "0" "" "0" 1
    rc=$?
fi

echo "CAFEOS_DOLPHIN_EXIT rc=$rc" | tee -a "$LOG_FILE" >&2
if [ "$rc" -ne 0 ]; then
    tail -n 60 "$LOG_FILE" >&2 || true
fi
exit "$rc"
