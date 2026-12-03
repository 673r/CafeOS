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
mkdir -p "$CFG_DIR" "$USER_DIR/GC" "$USER_DIR/StateSaves" "$USER_DIR/Shaders" "$USER_DIR/Load/Textures"
if [ -d /usr/share/cafeos/shaders ]; then
    cp -f /usr/share/cafeos/shaders/*.glsl "$USER_DIR/Shaders/" 2>/dev/null || true
fi

NAND_DIR="/var/lib/cafeos/nand"
if [ "$MODE" = "nand" ] && [ -d "$TARGET" ]; then
    NAND_DIR="$TARGET"
fi
HAS_REAL_NAND=0
if [ -f "$NAND_DIR/title/00000001/00000002/content/title.tmd" ] && [ -f "$NAND_DIR/sys/uid.sys" ]; then
    HAS_REAL_NAND=1
fi

if [ -d /var/lib/cafeos/textures/0000000100000002 ]; then
    ln -sfn /var/lib/cafeos/textures/0000000100000002 "$USER_DIR/Load/Textures/0000000100000002"
fi

# Force X11/XWayland for Qt/X11 since qt6-wayland is not installed in appliance rootfs
export QT_QPA_PLATFORM=xcb
export DISPLAY="${DISPLAY:-:0}"
export SDL_GAMECONTROLLER_ALLOW_STEAM_VIRTUAL_GAMEPAD=0

ARCH="$(uname -m)"
if [ "$ARCH" = "aarch64" ] || [ "$ARCH" = "arm64" ]; then
    CPU_CORE=4   # JITARM64
    IS_ARM64=1
else
    CPU_CORE=1   # JIT64
    IS_ARM64=0
fi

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
NATIVE_VK_ICD=""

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
            IR_SCALE=2
            POST_SHADER="CafeScale_CAS"
            RESAMPLE=0
            ;;
        *)
            IR_SCALE=2
            POST_SHADER=""
            RESAMPLE=0
            ;;
    esac
    if [ "$MODE" = "nand" ]; then
        IR_SCALE=2
        if [ "$GFX_BACKEND" = "Vulkan" ]; then
            ANISO=2
            SHADER_MODE=2
            WAIT_SHADERS=True
        else
            ANISO=2
            SHADER_MODE=3
            WAIT_SHADERS=False
        fi
        POST_SHADER=""
        RESAMPLE=0
    fi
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
    export MESA_SHADER_CACHE_DISABLE=false
    export MESA_DISK_CACHE_SINGLE_FILE=1
    for icd in /usr/share/vulkan/icd.d/*.json; do
        [ -f "$icd" ] || continue
        case "$(basename "$icd")" in
            lvp_icd*|virtio_icd*) continue ;;
        esac
        NATIVE_VK_ICD="$icd"
        break
    done
    if [ -n "$NATIVE_VK_ICD" ]; then
        GFX_BACKEND="Vulkan"
        export VK_ICD_FILENAMES="$NATIVE_VK_ICD"
        export VK_DRIVER_FILES="$NATIVE_VK_ICD"
        PREFER_GLES=False
    else
        GFX_BACKEND="OGL"
        if [ "$IS_ARM64" -eq 1 ]; then
            PREFER_GLES=True
        else
            PREFER_GLES=False
        fi
    fi
    BACKEND_MT=True
    SHADER_MODE=3
    WAIT_SHADERS=False
    USE_RMC_EFB_HACKS=0

    DT_MODEL=""
    if [ -r /proc/device-tree/model ]; then
        DT_MODEL="$(tr -d '\0' </proc/device-tree/model 2>/dev/null || true)"
    fi
    case "$DT_MODEL" in
        *"Raspberry Pi 4"*|*"Compute Module 4"*)
            IR_SCALE=1
            [ "$MODE" = "nand" ] && IR_SCALE=2
            ANISO=2
            POST_SHADER=""
            RESAMPLE=0
            ;;
        *"Raspberry Pi 5"*|*"Compute Module 5"*)
            IR_SCALE=2
            ANISO=4
            POST_SHADER=""
            RESAMPLE=0
            ;;
        *)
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
                    RESAMPLE=4
                    ;;
                *)
                    IR_SCALE=2
                    POST_SHADER="CafeScale_CAS"
                    RESAMPLE=4
                    ;;
            esac
            if [ "$MODE" = "nand" ]; then
                IR_SCALE=3
                ANISO=4
                POST_SHADER=""
                RESAMPLE=0
            fi
            ;;
    esac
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

# Auto-detect Nintendo GameCube USB Adapter (057e:0337), Bluetooth HCI, and active Wii Remotes / DolphinBar
HAS_BT_ADAPTER=0
HAS_ACTIVE_WIIMOTE=0
GC_ADAPTER_FOUND=0

if compgen -G "/sys/class/bluetooth/hci*" >/dev/null 2>&1; then
    HAS_BT_ADAPTER=1
fi
if compgen -G "/sys/bus/hid/devices/*057E:0306*" >/dev/null 2>&1 || \
   compgen -G "/sys/bus/hid/devices/*057e:0306*" >/dev/null 2>&1 || \
   compgen -G "/sys/bus/hid/devices/*057E:0330*" >/dev/null 2>&1 || \
   compgen -G "/sys/bus/hid/devices/*057e:0330*" >/dev/null 2>&1; then
    HAS_ACTIVE_WIIMOTE=1
fi
for udev in /sys/bus/usb/devices/*; do
    [ -f "$udev/idVendor" ] && [ -f "$udev/idProduct" ] || continue
    vid="$(tr -d '\n' <"$udev/idVendor" 2>/dev/null || true)"
    pid="$(tr -d '\n' <"$udev/idProduct" 2>/dev/null || true)"
    case "${vid}:${pid}" in
        057e:0337)
            GC_ADAPTER_FOUND=1
            SI_DEV0=12
            ;;
        057e:0306|057e:0330|0079:1802)
            HAS_ACTIVE_WIIMOTE=1
            ;;
    esac
done
SI_DEV_REST=0
if [ "$GC_ADAPTER_FOUND" -eq 1 ]; then
    SI_DEV_REST=12
fi

# Probe up to 4 connected SDL gamepads & whether each supports 6-axis Gyro/IMU
PAD_DEVS=()
PAD_GYROS=()
if [ -x /usr/bin/cafeos-pad-probe ]; then
    while IFS='|' read -r _pidx has_gyro pdev; do
        [ -n "$pdev" ] || continue
        PAD_DEVS+=("$pdev")
        PAD_GYROS+=("${has_gyro:-0}")
    done < <(/usr/bin/cafeos-pad-probe --all 2>/dev/null || true)
fi
PAD_COUNT="${#PAD_DEVS[@]}"
PAD_DEV="${PAD_DEVS[0]:-}"

WIIMOTE_MODE="auto"
if [ -f /etc/cafeos/input.conf ]; then
    # shellcheck disable=SC1091
    source /etc/cafeos/input.conf || true
    WIIMOTE_MODE="${CAFEOS_WIIMOTE_MODE:-auto}"
fi
if [ "$WIIMOTE_MODE" = "auto" ]; then
    if [ "$HAS_ACTIVE_WIIMOTE" -eq 1 ] || { [ "$HAS_BT_ADAPTER" -eq 1 ] && [ "$PAD_COUNT" -eq 0 ]; }; then
        WIIMOTE_MODE="real"
    else
        WIIMOTE_MODE="hybrid"
    fi
fi

# Auto-mount region-matched disc image into the real Wii Disc Channel in NAND mode
DEFAULT_ISO=""
if [ "$MODE" = "nand" ]; then
    if [ -f /etc/cafeos/disc.conf ]; then
        # shellcheck disable=SC1091
        source /etc/cafeos/disc.conf || true
    fi
    if [ -n "${CAFEOS_DISC_ISO:-}" ] && [ -f "$CAFEOS_DISC_ISO" ]; then
        DEFAULT_ISO="$CAFEOS_DISC_ISO"
    else
        NAND_REGION="EUR"
        if command -v python3 >/dev/null 2>&1 && [ -f "$NAND_DIR/title/00000001/00000002/data/setting.txt" ]; then
            NAND_REGION="$(python3 - "$NAND_DIR/title/00000001/00000002/data/setting.txt" 2>/dev/null <<'PYEOF' || echo EUR
import sys
data = bytearray(open(sys.argv[1], "rb").read(256))
k = 0x73B5DBFA
for i in range(len(data)):
    data[i] ^= k & 0xFF
    k = ((k << 1) | (k >> 31)) & 0xFFFFFFFF
txt = data.split(b"\x00", 1)[0].decode("ascii", "ignore")
for line in txt.splitlines():
    if line.startswith("AREA="):
        print(line.split("=", 1)[1].strip())
        break
PYEOF
            )"
            NAND_REGION="${NAND_REGION:-EUR}"
        fi

        best_score=-1
        for dir in /media/games /var/lib/cafeos/games; do
            [ -d "$dir" ] || continue
            while IFS= read -r cand; do
                [ -f "$cand" ] && [ -s "$cand" ] || continue
                lc="$(printf '%s' "$(basename "$cand")" | tr '[:upper:]' '[:lower:]')"
                score=0
                if [ "$NAND_REGION" = "EUR" ]; then
                    case "$lc" in
                        *europe*|*pal*|*"(eur)"*) score=$((score + 100)) ;;
                    esac
                elif [ "$NAND_REGION" = "USA" ]; then
                    case "$lc" in
                        *usa*|*ntsc*|*"(us)"*) score=$((score + 100)) ;;
                    esac
                fi
                case "$lc" in
                    *.rvz|*.wbfs) score=$((score + 20)) ;;
                    *.gcz|*.gcm) score=$((score + 10)) ;;
                    *.iso) score=$((score + 5)) ;;
                esac
                if [ "$score" -gt "$best_score" ]; then
                    best_score="$score"
                    DEFAULT_ISO="$cand"
                fi
            done < <(find "$dir" -maxdepth 2 -type f \( -iname '*.rvz' -o -iname '*.wbfs' -o -iname '*.iso' -o -iname '*.gcz' -o -iname '*.gcm' \) 2>/dev/null | LC_ALL=C sort)
        done
    fi
fi

if [ "$MODE" = "nand" ]; then
    SHOW_HUD="False"
    EFB_ACCESS="False"
    SKIP_DUP_XFB="True"
    IR_AUTOHIDE="False"
    FORCE_TRUE_COLOR="False"
else
    SHOW_HUD="True"
    EFB_ACCESS="False"
    SKIP_DUP_XFB="True"
    IR_AUTOHIDE="True"
    FORCE_TRUE_COLOR="False"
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

    local default_iso_line=""
    if [ "$MODE" = "nand" ] && [ -n "$DEFAULT_ISO" ] && [ -f "$DEFAULT_ISO" ]; then
        default_iso_line="DefaultISO = $DEFAULT_ISO"
    fi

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
WiiKeyboard = True
WiimoteContinuousScanning = True
WiimoteEnableSpeaker = True
FallbackRegion = 2
AudioStretch = True
AudioStretchMaxLatency = 120
AudioLatency = 50
SelectedLanguage = 0
OverclockEnable = $OC_ENABLE
Overclock = $OC_RATE
SIDevice0 = $SI_DEV0
SIDevice1 = $SI_DEV_REST
SIDevice2 = $SI_DEV_REST
SIDevice3 = $SI_DEV_REST
${default_iso_line}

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
HideCursor = True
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
    if [ "$HAS_REAL_NAND" -eq 1 ]; then
        echo "NANDRootPath = $NAND_DIR" >> "$CFG_DIR/Dolphin.ini"
    fi

    cat > "$CFG_DIR/GFX.ini" <<EOF
[Settings]
AspectRatio = $ASPECT
WaitForShadersBeforeStarting = $wait_shaders
ShaderCompilationMode = $shader_mode
BackendMultithreading = $backend_mt
PreferGLES = $prefer_gles
ShowFPS = $SHOW_HUD
ShowVPS = $SHOW_HUD
ShowSpeed = $SHOW_HUD
InternalResolution = $ir_scale
MSAA = 0
SSAA = False
EnablePixelLighting = False
FastDepthCalc = True
EnableGPUTextureDecoding = False
SafeTextureCacheColorSamples = 128
HiresTextures = True
CacheHiresTextures = False
VSync = False

[Enhancements]
MaxAnisotropy = $aniso
DisableCopyFilter = True
ArbitraryMipmapDetection = False
ForceTrueColor = $FORCE_TRUE_COLOR
OutputResampling = $resample
PostProcessingShader = $post_shader

[Hacks]
EFBAccessEnable = $EFB_ACCESS
EFBAccessDeferInvalidation = True
EFBEmulateFormatChanges = False
EFBToTextureEnable = True
XFBToTextureEnable = True
ForceProgressive = True
DeferEFBCopies = True
SkipDuplicateXFBs = $SKIP_DUP_XFB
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

write_wiimote_gamepad_section() {
    local slot="$1"
    local dev="$2"
    local has_gyro="$3"
    local is_p1="$4"

    local kb_a="" kb_b="" kb_1="" kb_2="" kb_m="" kb_p="" kb_home=""
    local kb_up="" kb_dn="" kb_lt="" kb_rt="" kb_mu="" kb_md="" kb_ml="" kb_mr=""
    local kb_shk="" kb_c="" kb_z="" kb_nu="" kb_nd="" kb_nl="" kb_nr=""
    if [ "$is_p1" -eq 1 ]; then
        kb_a=" | \`XInput2/0/Virtual core pointer:Click 1\` | \`XInput2/0/Virtual core keyboard:Return\` | \`XInput2/0/Virtual core keyboard:X\`"
        kb_b=" | \`XInput2/0/Virtual core pointer:Click 3\` | \`XInput2/0/Virtual core keyboard:Z\` | \`XInput2/0/Virtual core keyboard:BackSpace\`"
        kb_1=" | \`XInput2/0/Virtual core keyboard:1\`"
        kb_2=" | \`XInput2/0/Virtual core keyboard:2\`"
        kb_m=" | \`XInput2/0/Virtual core keyboard:BackSpace\` | \`XInput2/0/Virtual core keyboard:minus\`"
        kb_p=" | \`XInput2/0/Virtual core keyboard:Escape\` | \`XInput2/0/Virtual core keyboard:equal\`"
        kb_home="Buttons/Home = \`XInput2/0/Virtual core keyboard:F2\`"
        kb_up=" | \`XInput2/0/Virtual core keyboard:Up\`"
        kb_dn=" | \`XInput2/0/Virtual core keyboard:Down\`"
        kb_lt=" | \`XInput2/0/Virtual core keyboard:Left\`"
        kb_rt=" | \`XInput2/0/Virtual core keyboard:Right\`"
        kb_mu=" | \`XInput2/0/Virtual core pointer:Cursor Y-\`"
        kb_md=" | \`XInput2/0/Virtual core pointer:Cursor Y+\`"
        kb_ml=" | \`XInput2/0/Virtual core pointer:Cursor X-\`"
        kb_mr=" | \`XInput2/0/Virtual core pointer:Cursor X+\`"
        kb_shk=" | \`XInput2/0/Virtual core keyboard:space\`"
        kb_c=" | \`XInput2/0/Virtual core keyboard:C\`"
        kb_z=" | \`XInput2/0/Virtual core keyboard:Shift_L\`"
        kb_nu=" | \`XInput2/0/Virtual core keyboard:W\` | \`XInput2/0/Virtual core keyboard:Up\`"
        kb_nd=" | \`XInput2/0/Virtual core keyboard:S\` | \`XInput2/0/Virtual core keyboard:Down\`"
        kb_nl=" | \`XInput2/0/Virtual core keyboard:A\` | \`XInput2/0/Virtual core keyboard:Left\`"
        kb_nr=" | \`XInput2/0/Virtual core keyboard:D\` | \`XInput2/0/Virtual core keyboard:Right\`"
    fi

    cat >> "$CFG_DIR/WiimoteNew.ini" <<EOF
[Wiimote${slot}]
Source = 1
Extension = Nunchuk
Options/Motion Plus = True
Device = $dev
Buttons/A = \`Button S\`${kb_a}
Buttons/B = \`Button E\` | \`Trigger R\`${kb_b}
Buttons/1 = \`Button W\`${kb_1}
Buttons/2 = \`Button N\`${kb_2}
Buttons/- = \`Back\`${kb_m}
Buttons/+ = \`Start\`${kb_p}
${kb_home}
D-Pad/Up = \`Pad N\`${kb_up}
D-Pad/Down = \`Pad S\`${kb_dn}
D-Pad/Left = \`Pad W\`${kb_lt}
D-Pad/Right = \`Pad E\`${kb_rt}
IR/Up = deadzone(\`Right Y-\`, 0.18)${kb_mu}
IR/Down = deadzone(\`Right Y+\`, 0.18)${kb_md}
IR/Left = deadzone(\`Right X-\`, 0.18)${kb_ml}
IR/Right = deadzone(\`Right X+\`, 0.18)${kb_mr}
IR/Auto-Hide = $IR_AUTOHIDE
IR/Vertical Offset = 19.000000
IR/Total Yaw = 24.000000
IR/Total Pitch = 18.000000
IR/Dead Zone = 0.000000
IR/Relative Input = False
Shake/X = \`Thumb L\`${kb_shk}
Shake/Y = \`Thumb L\`${kb_shk}
Shake/Z = \`Thumb L\`${kb_shk}
Rumble/Motor = \`Motor L\` | \`Motor R\`
IMUAccelerometer/Up = \`Accel Up\`
IMUAccelerometer/Down = \`Accel Down\`
IMUAccelerometer/Left = \`Accel Left\`
IMUAccelerometer/Right = \`Accel Right\`
IMUAccelerometer/Forward = \`Accel Forward\`
IMUAccelerometer/Backward = \`Accel Backward\`
IMUGyroscope/Pitch Up = \`Gyro Pitch Up\`
IMUGyroscope/Pitch Down = \`Gyro Pitch Down\`
IMUGyroscope/Roll Left = \`Gyro Roll Left\`
IMUGyroscope/Roll Right = \`Gyro Roll Right\`
IMUGyroscope/Yaw Left = \`Gyro Yaw Left\`
IMUGyroscope/Yaw Right = \`Gyro Yaw Right\`
EOF
    if [ "$has_gyro" -eq 1 ]; then
        cat >> "$CFG_DIR/WiimoteNew.ini" <<'EOF'
IMUIR/Enabled = True
IMUIR/Recenter = `Thumb R`
EOF
    fi
    cat >> "$CFG_DIR/WiimoteNew.ini" <<EOF
Nunchuk/Buttons/C = \`Shoulder R\` | \`Shoulder L\`${kb_c}
Nunchuk/Buttons/Z = \`Trigger L\`${kb_z}
Nunchuk/Stick/Up = \`Left Y-\`${kb_nu}
Nunchuk/Stick/Down = \`Left Y+\`${kb_nd}
Nunchuk/Stick/Left = \`Left X-\`${kb_nl}
Nunchuk/Stick/Right = \`Left X+\`${kb_nr}

EOF
}

write_gcpad_section() {
    local slot="$1"
    local dev="$2"
    local is_p1="$3"

    local kb_a="" kb_b="" kb_x="" kb_y="" kb_z="" kb_st=""
    local kb_mu="" kb_md="" kb_ml="" kb_mr=""
    local kb_cu="" kb_cd="" kb_cl="" kb_cr=""
    local kb_tl="" kb_tr="" kb_du="" kb_dd="" kb_dl="" kb_dr=""
    if [ "$is_p1" -eq 1 ]; then
        kb_a=" | \`XInput2/0/Virtual core keyboard:X\` | \`XInput2/0/Virtual core keyboard:Return\`"
        kb_b=" | \`XInput2/0/Virtual core keyboard:Z\` | \`XInput2/0/Virtual core keyboard:BackSpace\`"
        kb_x=" | \`XInput2/0/Virtual core keyboard:E\`"
        kb_y=" | \`XInput2/0/Virtual core keyboard:Q\`"
        kb_z=" | \`XInput2/0/Virtual core keyboard:C\`"
        kb_st=" | \`XInput2/0/Virtual core keyboard:Escape\`"
        kb_mu=" | \`XInput2/0/Virtual core keyboard:W\` | \`XInput2/0/Virtual core keyboard:Up\`"
        kb_md=" | \`XInput2/0/Virtual core keyboard:S\` | \`XInput2/0/Virtual core keyboard:Down\`"
        kb_ml=" | \`XInput2/0/Virtual core keyboard:A\` | \`XInput2/0/Virtual core keyboard:Left\`"
        kb_mr=" | \`XInput2/0/Virtual core keyboard:D\` | \`XInput2/0/Virtual core keyboard:Right\`"
        kb_cu=" | \`XInput2/0/Virtual core keyboard:I\`"
        kb_cd=" | \`XInput2/0/Virtual core keyboard:K\`"
        kb_cl=" | \`XInput2/0/Virtual core keyboard:J\`"
        kb_cr=" | \`XInput2/0/Virtual core keyboard:L\`"
        kb_tl=" | \`XInput2/0/Virtual core keyboard:Shift_L\`"
        kb_tr=" | \`XInput2/0/Virtual core keyboard:V\`"
        kb_du=" | \`XInput2/0/Virtual core keyboard:T\`"
        kb_dd=" | \`XInput2/0/Virtual core keyboard:G\`"
        kb_dl=" | \`XInput2/0/Virtual core keyboard:F\`"
        kb_dr=" | \`XInput2/0/Virtual core keyboard:H\`"
    fi

    cat >> "$CFG_DIR/GCPadNew.ini" <<EOF
[GCPad${slot}]
Device = $dev
Buttons/A = \`Button S\`${kb_a}
Buttons/B = \`Button E\`${kb_b}
Buttons/X = \`Button W\`${kb_x}
Buttons/Y = \`Button N\`${kb_y}
Buttons/Z = \`Shoulder R\`${kb_z}
Buttons/Start = \`Start\`${kb_st}
Main Stick/Up = \`Left Y-\`${kb_mu}
Main Stick/Down = \`Left Y+\`${kb_md}
Main Stick/Left = \`Left X-\`${kb_ml}
Main Stick/Right = \`Left X+\`${kb_mr}
C-Stick/Up = \`Right Y-\`${kb_cu}
C-Stick/Down = \`Right Y+\`${kb_cd}
C-Stick/Left = \`Right X-\`${kb_cl}
C-Stick/Right = \`Right X+\`${kb_cr}
Triggers/L = \`Trigger L\`${kb_tl}
Triggers/R = \`Trigger R\`${kb_tr}
D-Pad/Up = \`Pad N\`${kb_du}
D-Pad/Down = \`Pad S\`${kb_dd}
D-Pad/Left = \`Pad W\`${kb_dl}
D-Pad/Right = \`Pad E\`${kb_dr}
Rumble/Motor = \`Motor L\` | \`Motor R\`

EOF
}

SECONDARY_WIIMOTE_SOURCE=0
if [ "$WIIMOTE_MODE" = "real" ] || [ "$WIIMOTE_MODE" = "hybrid" ]; then
    SECONDARY_WIIMOTE_SOURCE=2
fi

: > "$CFG_DIR/WiimoteNew.ini"
if [ "$WIIMOTE_MODE" = "real" ]; then
    for s in 1 2 3 4; do
        printf '[Wiimote%d]\nSource = 2\n' "$s" >> "$CFG_DIR/WiimoteNew.ini"
    done
elif [ "$PAD_COUNT" -gt 0 ]; then
    for i in "${!PAD_DEVS[@]}"; do
        slot=$((i + 1))
        is_p1=0
        [ "$slot" -eq 1 ] && is_p1=1
        write_wiimote_gamepad_section "$slot" "${PAD_DEVS[$i]}" "${PAD_GYROS[$i]}" "$is_p1"
    done
    for s in $(seq $((PAD_COUNT + 1)) 4); do
        printf '[Wiimote%d]\nSource = %d\n' "$s" "$SECONDARY_WIIMOTE_SOURCE" >> "$CFG_DIR/WiimoteNew.ini"
    done
else
cat > "$CFG_DIR/WiimoteNew.ini" <<EOF
[Wiimote1]
Source = 1
Extension = Nunchuk
Options/Motion Plus = True
Device = XInput2/0/Virtual core keyboard
Buttons/A = \`XInput2/0/Virtual core pointer:Click 1\` | \`Return\` | \`X\`
Buttons/B = \`XInput2/0/Virtual core pointer:Click 3\` | \`Z\` | \`BackSpace\`
Buttons/1 = \`1\`
Buttons/2 = \`2\`
Buttons/- = \`BackSpace\` | \`minus\`
Buttons/+ = \`Escape\` | \`equal\`
Buttons/Home = \`F2\`
D-Pad/Up = \`Up\`
D-Pad/Down = \`Down\`
D-Pad/Left = \`Left\`
D-Pad/Right = \`Right\`
IR/Up = \`XInput2/0/Virtual core pointer:Cursor Y-\`
IR/Down = \`XInput2/0/Virtual core pointer:Cursor Y+\`
IR/Left = \`XInput2/0/Virtual core pointer:Cursor X-\`
IR/Right = \`XInput2/0/Virtual core pointer:Cursor X+\`
IR/Auto-Hide = $IR_AUTOHIDE
IR/Vertical Offset = 19.000000
IR/Total Yaw = 24.000000
IR/Total Pitch = 18.000000
IR/Dead Zone = 0.000000
IR/Relative Input = False
Shake/X = \`space\`
Shake/Y = \`space\`
Shake/Z = \`space\`
Nunchuk/Buttons/C = \`C\`
Nunchuk/Buttons/Z = \`Shift_L\`
Nunchuk/Stick/Up = \`W\` | \`Up\`
Nunchuk/Stick/Down = \`S\` | \`Down\`
Nunchuk/Stick/Left = \`A\` | \`Left\`
Nunchuk/Stick/Right = \`D\` | \`Right\`

[Wiimote2]
Source = $SECONDARY_WIIMOTE_SOURCE
[Wiimote3]
Source = $SECONDARY_WIIMOTE_SOURCE
[Wiimote4]
Source = $SECONDARY_WIIMOTE_SOURCE
EOF
fi

: > "$CFG_DIR/GCPadNew.ini"
if [ "$PAD_COUNT" -gt 0 ]; then
    for i in "${!PAD_DEVS[@]}"; do
        slot=$((i + 1))
        is_p1=0
        [ "$slot" -eq 1 ] && is_p1=1
        write_gcpad_section "$slot" "${PAD_DEVS[$i]}" "$is_p1"
    done
else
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

    echo "CAFEOS_DOLPHIN_START mode=$MODE target=$TARGET gpu=$GPU_MODE backend=$backend gles=$prefer_gles mt=$backend_mt ir=$ir_scale shader=${post_shader:-none} oc=$OC_ENABLE pads=$PAD_COUNT pad=${PAD_DEV:-none} wiimote_mode=$WIIMOTE_MODE bt_hw=$HAS_BT_ADAPTER active_wii=$HAS_ACTIVE_WIIMOTE disc=${DEFAULT_ISO:-none} display=$DISPLAY wayland=${WAYLAND_DISPLAY:-<unset>}" | tee -a "$LOG_FILE" >&2

    local noesc_pre=""
    if [ -f /usr/lib/libcafeos-dolphin-noesc.so ]; then
        noesc_pre="/usr/lib/libcafeos-dolphin-noesc.so"
    fi

    if [ "$MODE" = "nand" ]; then
        if [ -n "$NOGUI_BIN" ]; then
            if [ -n "$noesc_pre" ]; then
                env LD_PRELOAD="$noesc_pre" "$NOGUI_BIN" -p x11 -n 0000000100000002 >>"$LOG_FILE" 2>&1
            else
                "$NOGUI_BIN" -p x11 -n 0000000100000002 >>"$LOG_FILE" 2>&1
            fi
        else
            "$GUI_BIN" -b -n 0000000100000002 >>"$LOG_FILE" 2>&1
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

if [ "$is_crash" -eq 1 ] && [ "$elapsed" -le 20 ] && { [ "$GPU_MODE" = "virgl3d" ] || { [ "$GPU_MODE" = "native" ] && [ "$GFX_BACKEND" = "Vulkan" ]; }; }; then
    fallback_gles="False"
    if [ "$GPU_MODE" = "virgl3d" ] || [ "$IS_ARM64" -eq 1 ]; then
        fallback_gles="True"
    fi
    echo "CAFEOS_DOLPHIN_CRASH_FALLBACK prev_rc=$rc prev_backend=$GFX_BACKEND elapsed=${elapsed}s -> OGL safe mode" | tee -a "$LOG_FILE" >&2
    run_dolphin_attempt "OGL" "$fallback_gles" "False" "0" "False" "1" "0" "" "0" 1
    rc=$?
fi

echo "CAFEOS_DOLPHIN_EXIT rc=$rc" | tee -a "$LOG_FILE" >&2
if [ "$rc" -ne 0 ]; then
    tail -n 60 "$LOG_FILE" >&2 || true
fi
exit "$rc"
