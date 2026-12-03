#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=scripts/env.sh
source "$SCRIPT_DIR/env.sh"

ARCH="${ARCH:-arm64}"
OUT_DIR="$CAFEOS_ROOT/build/out/$ARCH"
GAMES_DIR="$CAFEOS_ROOT/games"
UTM_BUNDLE="$OUT_DIR/CafeOS.utm"
UTM_DATA="$UTM_BUNDLE/Data"
UTM_GAMES="$UTM_DATA/games"
SERIAL_LOG="$OUT_DIR/utm-serial.log"
SERIAL_PORT="${CAFEOS_UTM_SERIAL_PORT:-4444}"
DEBUG_LOG="$UTM_DATA/debug.log"
QMP_PORT="${CAFEOS_UTM_QMP_PORT:-4445}"

HOST_CPUS="$(sysctl -n hw.ncpu 2>/dev/null || echo 4)"
if [ "$HOST_CPUS" -ge 10 ]; then
    DEFAULT_SMP=8
elif [ "$HOST_CPUS" -gt 6 ]; then
    DEFAULT_SMP=6
elif [ "$HOST_CPUS" -gt 2 ]; then
    DEFAULT_SMP=$((HOST_CPUS - 1))
else
    DEFAULT_SMP=2
fi
UTM_SMP="${UTM_SMP:-$DEFAULT_SMP}"
UTM_MEM="${UTM_MEM:-4096}"

MODE="run"
UTM_DEBUG_LOG="${CAFEOS_UTM_DEBUG:-0}"
UTM_FULLSCREEN="${CAFEOS_UTM_FULLSCREEN:-0}"
for arg in "$@"; do
    case "$arg" in
        --build-only) MODE="build" ;;
        --verify) MODE="verify" ;;
        --stop) MODE="stop" ;;
        --fullscreen) UTM_FULLSCREEN=1 ;;
        --debug) UTM_DEBUG_LOG=1 ;;
        --help|-h)
            echo "Usage: $0 [--build-only | --verify | --stop] [--fullscreen] [--debug]"
            exit 0
            ;;
        *)
            echo "Unknown option: $arg" >&2
            echo "Usage: $0 [--build-only | --verify | --stop] [--fullscreen] [--debug]" >&2
            exit 2
            ;;
    esac
done

if [ "$MODE" = "stop" ]; then
    if command -v utmctl >/dev/null 2>&1; then
        utmctl stop CafeOS >/dev/null 2>&1 || true
    fi
    pkill -f "cafeos-pad-host" >/dev/null 2>&1 || true
    echo "[CafeOS UTM] Requested stop for CafeOS."
    exit 0
fi

PAD_HOST_SRC="$CAFEOS_ROOT/tools/cafeos-pad-host.swift"
PAD_HOST_BIN="$OUT_DIR/cafeos-pad-host"
PAD_HOST_LOG="$OUT_DIR/utm-pad-host.log"

ensure_pad_host() {
    if [ ! -f "$PAD_HOST_SRC" ]; then
        return 0
    fi
    if ! command -v swiftc >/dev/null 2>&1; then
        echo "[CafeOS UTM] WARN: swiftc not found; skipping host DualShock bridge." >&2
        return 0
    fi
    if [ ! -x "$PAD_HOST_BIN" ] || [ "$PAD_HOST_SRC" -nt "$PAD_HOST_BIN" ]; then
        echo "[CafeOS UTM] Compiling cafeos-pad-host..."
        swiftc -O -framework GameController -framework Foundation -o "$PAD_HOST_BIN" "$PAD_HOST_SRC"
    fi
    pkill -f "$PAD_HOST_BIN" >/dev/null 2>&1 || true
    nohup "$PAD_HOST_BIN" >"$PAD_HOST_LOG" 2>&1 &
    sleep 0.3
}

if [ "$ARCH" != "arm64" ]; then
    echo "[CafeOS UTM] ERROR: run-utm.sh currently supports arm64 only." >&2
    exit 1
fi

for req in "$OUT_DIR/vmlinuz" "$OUT_DIR/initrd.img" "$OUT_DIR/rootfs.ext4"; do
    if [ ! -f "$req" ]; then
        echo "[CafeOS UTM] Missing required artifact: $req. Run ./scripts/build-os.sh first." >&2
        exit 1
    fi
done

if pgrep -fl 'qemu-system|QEMULauncher' >/dev/null 2>&1; then
    echo "[CafeOS UTM] ERROR: QEMU/UTM VM appears to be running and locking rootfs.ext4:" >&2
    pgrep -fl 'qemu-system|QEMULauncher' >&2 || true
    echo "Stop the running VM before updating/launching CafeOS.utm." >&2
    exit 1
fi

if [ ! -d /Applications/UTM.app ]; then
    echo "[CafeOS UTM] ERROR: /Applications/UTM.app not found. Install via: brew install --cask utm" >&2
    exit 1
fi

write_config_plist() {
    local with_qmp="${1:-0}"
    python3 - "$UTM_BUNDLE/config.plist" "$UTM_SMP" "$UTM_MEM" "$UTM_GAMES" "$SERIAL_PORT" "$with_qmp" "$QMP_PORT" "$UTM_DEBUG_LOG" <<'PYEOF'
import plistlib, sys

cfg_path, smp_s, mem_s, games_dir, serial_port_s, with_qmp_s, qmp_port_s, dbg_s = sys.argv[1:9]
smp = int(smp_s)
mem = int(mem_s)
serial_port = int(serial_port_s)
with_qmp = int(with_qmp_s)
qmp_port = int(qmp_port_s)
debug_log = bool(int(dbg_s))

kernel_cmdline = '"root=LABEL=CAFEOS_ROOT rw quiet loglevel=0 rd.systemd.show_status=false systemd.show_status=false vt.global_cursor_default=0 console=ttyAMA0 video=Virtual-1:1920x1080@60"'
if with_qmp:
    kernel_cmdline = '"root=LABEL=CAFEOS_ROOT rw loglevel=3 vt.global_cursor_default=0 console=ttyAMA0 video=Virtual-1:1920x1080@60 systemd.journald.forward_to_console=1"'

extra_args = [
    "-append",
    kernel_cmdline,
    "-global",
    "virtio-gpu-gl-pci.xres=1920",
    "-global",
    "virtio-gpu-gl-pci.yres=1080",
    "-virtfs",
    f"local,path={games_dir},mount_tag=cafeos_games,security_model=none,readonly=on",
]
if with_qmp:
    extra_args.extend(["-qmp", f"tcp:127.0.0.1:{qmp_port},server=on,wait=off"])

cfg = {
    "ConfigurationVersion": 4,
    "Backend": "QEMU",
    "Information": {
        "Icon": "linux",
        "IconCustom": False,
        "Name": "CafeOS",
        "Notes": "CafeOS Wii Console (ARM64 Apple Silicon Metal/VirGL 3D)",
        "UUID": "C4FE0500-5749-4900-8000-000000000001",
    },
    "System": {
        "Architecture": "aarch64",
        "CPU": "default",
        "CPUCount": smp,
        "CPUFlagsAdd": [],
        "CPUFlagsRemove": [],
        "ForceMulticore": False,
        "JITCacheSize": 0,
        "MemorySize": mem,
        "Target": "virt",
    },
    "QEMU": {
        "AdditionalArguments": extra_args,
        "BalloonDevice": False,
        "DebugLog": debug_log,
        "Hypervisor": True,
        "InterruptRemapping": False,
        "MachinePropertyOverride": "",
        "MemoryLock": False,
        "PS2Controller": False,
        "RNGDevice": True,
        "RTCLocalTime": False,
        "TPMDevice": False,
        "TSO": False,
        "UEFIBoot": False,
    },
    "Display": [
        {
            "DownscalingFilter": "Linear",
            "DynamicResolution": False,
            "Hardware": "virtio-gpu-gl-pci",
            "NativeResolution": True,
            "UpscalingFilter": "Linear",
        }
    ],
    "Sound": [
        {
            "Hardware": "intel-hda",
        }
    ],
    "Network": [
        {
            "Hardware": "virtio-net-pci",
            "IsolateFromHost": False,
            "MacAddress": "52:54:00:CA:FE:01",
            "Mode": "Emulated",
            "PortForward": [],
        }
    ],
    "Sharing": {
        "ClipboardSharing": True,
        "DirectoryShareMode": "None",
        "DirectoryShareReadOnly": True,
    },
    "Input": {
        "MaximumUsbShare": 3,
        "UsbBusSupport": "3.0",
        "UsbSharing": True,
    },
    "Serial": [
        {
            "Mode": "TcpServer",
            "RemoteConnectionAllowed": False,
            "Target": "Auto",
            "TcpPort": serial_port,
            "WaitForConnection": False,
        }
    ],
    "Drive": [
        {
            "Identifier": "11111111-1111-4111-8111-111111111101",
            "ImageName": "vmlinuz",
            "ImageType": "LinuxKernel",
            "Interface": "None",
            "InterfaceVersion": 1,
            "ReadOnly": True,
        },
        {
            "Identifier": "11111111-1111-4111-8111-111111111102",
            "ImageName": "initrd.img",
            "ImageType": "LinuxInitrd",
            "Interface": "None",
            "InterfaceVersion": 1,
            "ReadOnly": True,
        },
        {
            "Identifier": "11111111-1111-4111-8111-111111111103",
            "ImageName": "rootfs.ext4",
            "ImageType": "Disk",
            "Interface": "VirtIO",
            "InterfaceVersion": 1,
            "ReadOnly": False,
        },
    ],
}

with open(cfg_path, "wb") as fp:
    plistlib.dump(cfg, fp, fmt=plistlib.FMT_XML, sort_keys=False)
PYEOF
}

build_utm_bundle() {
    local with_qmp="${1:-0}"

    # Close UTM cleanly before editing bundle so UTM does not overwrite config.plist
    if pgrep -x UTM >/dev/null 2>&1; then
        killall UTM >/dev/null 2>&1 || true
        sleep 1
    fi

    mkdir -p "$UTM_DATA" "$UTM_GAMES" "$GAMES_DIR"

    # Zero-copy APFS hardlinks keep rootfs.ext4 shared with sync-cafeos.sh without eating root disk space
    ln -f "$OUT_DIR/vmlinuz" "$UTM_DATA/vmlinuz"
    ln -f "$OUT_DIR/initrd.img" "$UTM_DATA/initrd.img"
    ln -f "$OUT_DIR/rootfs.ext4" "$UTM_DATA/rootfs.ext4"

    # Refresh hardlinked game ISOs inside Data/games/ so UTM sandbox grants read access automatically
    find "$UTM_GAMES" -maxdepth 1 -type f -delete 2>/dev/null || true
    for f in "$GAMES_DIR"/*; do
        [ -f "$f" ] || continue
        ln -f "$f" "$UTM_GAMES/$(basename "$f")"
    done

    write_config_plist "$with_qmp"
    echo "[CafeOS UTM] Built bundle at: $UTM_BUNDLE"
}

if [ "$MODE" = "build" ]; then
    build_utm_bundle 0
    exit 0
fi

launch_utm_vm() {
    open -a UTM "$UTM_BUNDLE"
    sleep 3
    if pgrep -fl QEMULauncher >/dev/null 2>&1; then
        return 0
    fi
    if command -v utmctl >/dev/null 2>&1; then
        if utmctl start CafeOS >/dev/null 2>&1; then
            for _ in 1 2 3 4; do
                if pgrep -fl QEMULauncher >/dev/null 2>&1; then
                    return 0
                fi
                sleep 1
            done
        fi
    fi
    echo "[CafeOS UTM] UTM opened CafeOS. Click Play (▶) in the UTM window to start (or grant Terminal Automation permission for utmctl)." >&2
    return 1
}

if [ "$MODE" = "verify" ]; then
    rm -f "$SERIAL_LOG" "$DEBUG_LOG" "$OUT_DIR"/utm-verify-*.png "$OUT_DIR"/utm-verify-*.ppm
    touch "$SERIAL_LOG"
    ensure_pad_host
    build_utm_bundle 1

    python3 -c '
import socket, sys, time
host, port_s, log_path = sys.argv[1:4]
port = int(port_s)
deadline = time.time() + 45
sock = None
while time.time() < deadline:
    try:
        s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
        s.settimeout(2)
        s.connect((host, port))
        s.settimeout(None)
        sock = s
        break
    except OSError:
        time.sleep(0.2)
if sock is None:
    sys.exit(0)
with open(log_path, "ab", buffering=0) as fp:
    while True:
        data = sock.recv(4096)
        if not data:
            break
        fp.write(data)
' "127.0.0.1" "$SERIAL_PORT" "$SERIAL_LOG" &
    SERIAL_READER_PID=$!
    trap 'kill "$SERIAL_READER_PID" >/dev/null 2>&1 || true' EXIT

    if ! launch_utm_vm; then
        echo "[CafeOS UTM Verify] ERROR: Could not auto-start UTM VM via utmctl." >&2
        kill "$SERIAL_READER_PID" >/dev/null 2>&1 || true
        pkill -f "$PAD_HOST_BIN" >/dev/null 2>&1 || true
        exit 1
    fi

    echo "[CafeOS UTM Verify] Waiting for CAFEOS_SHELL_READY in $SERIAL_LOG..."
    deadline=$((SECONDS + 90))
    while [ $SECONDS -lt $deadline ]; do
        if grep -q "CAFEOS_SHELL_READY" "$SERIAL_LOG" 2>/dev/null; then
            echo "[CafeOS UTM Verify] CAFEOS_SHELL_READY detected!"
            break
        fi
        sleep 1
    done

    if ! grep -q "CAFEOS_SHELL_READY" "$SERIAL_LOG" 2>/dev/null; then
        echo "[CafeOS UTM Verify] ERROR: Timed out waiting for CAFEOS_SHELL_READY" >&2
        [ -f "$DEBUG_LOG" ] && tail -n 60 "$DEBUG_LOG" >&2 || true
        [ -f "$SERIAL_LOG" ] && tail -n 60 "$SERIAL_LOG" >&2 || true
        kill "$SERIAL_READER_PID" >/dev/null 2>&1 || true
        pkill -f "$PAD_HOST_BIN" >/dev/null 2>&1 || true
        utmctl stop CafeOS >/dev/null 2>&1 || true
        exit 1
    fi

    sleep 2
    python3 - "127.0.0.1" "$QMP_PORT" "$OUT_DIR" <<'PYEOF'
import json, socket, subprocess, sys, time

host, port_s, out_dir = sys.argv[1:4]
port = int(port_s)

s = socket.socket(socket.AF_INET, socket.SOCK_STREAM)
s.settimeout(10)
for _ in range(20):
    try:
        s.connect((host, port))
        break
    except OSError:
        time.sleep(0.5)
else:
    raise RuntimeError(f"Could not connect to QMP {host}:{port}")

def recv_msg():
    buf = b""
    while True:
        chunk = s.recv(4096)
        if not chunk:
            break
        buf += chunk
        if b"\n" in buf:
            for line in buf.splitlines():
                line = line.strip()
                if not line:
                    continue
                obj = json.loads(line.decode("utf-8"))
                if "return" in obj or "error" in obj or "QMP" in obj:
                    return obj
    return {}

def cmd(execute, arguments=None):
    payload = {"execute": execute}
    if arguments is not None:
        payload["arguments"] = arguments
    s.sendall((json.dumps(payload) + "\r\n").encode("utf-8"))
    return recv_msg()

def move_abs(x, y):
    ax = int(max(0, min(32767, x * 32767 // 1280)))
    ay = int(max(0, min(32767, y * 32767 // 720)))
    cmd("input-send-event", {"events": [
        {"type": "abs", "data": {"axis": "x", "value": ax}},
        {"type": "abs", "data": {"axis": "y", "value": ay}},
    ]})

def click_abs(x, y):
    move_abs(x, y)
    time.sleep(0.15)
    cmd("input-send-event", {"events": [{"type": "btn", "data": {"down": True, "button": "left"}}]})
    time.sleep(0.1)
    cmd("input-send-event", {"events": [{"type": "btn", "data": {"down": False, "button": "left"}}]})

def capture_utm_window(out_png):
    swift_code = """
import CoreGraphics
import Foundation
if let list = CGWindowListCopyWindowInfo([.optionAll], kCGNullWindowID) as? [[String: Any]] {
    for w in list {
        let owner = w[kCGWindowOwnerName as String] as? String ?? ""
        let name = w[kCGWindowName as String] as? String ?? ""
        let layer = w[kCGWindowLayer as String] as? Int ?? 0
        if owner.contains("UTM") && layer == 0 && name.contains("CafeOS") {
            if let wid = w[kCGWindowNumber as String] as? Int {
                print(wid)
                break
            }
        }
    }
}
"""
    wid = subprocess.check_output(["swift", "-e", swift_code], text=True).strip()
    if wid:
        subprocess.run(["screencapture", "-x", "-l", wid, out_png], check=False)
        return True
    return False

recv_msg()
cmd("qmp_capabilities")
print(f"[QMP {time.time():.2f}] Sending Boot Enter", flush=True)
cmd("send-key", {"keys": [{"type": "qcode", "data": "ret"}]}) # Boot safety screen
time.sleep(1.5)
print(f"[QMP {time.time():.2f}] Clicking Slot 8", flush=True)
click_abs(234, 432) # Slot 8 -> Mario Kart Wii preview
time.sleep(1.2)
print(f"[QMP {time.time():.2f}] Clicking Start", flush=True)
click_abs(860, 622) # Start button -> launch Mario Kart Wii

# Wait for CAFEOS_DOLPHIN_START in serial log before counting 18s of gameplay
serial_path = f"{out_dir}/utm-serial.log"
t_wait = time.time()
while time.time() - t_wait < 20.0:
    try:
        with open(serial_path, "r", errors="ignore") as fp:
            if "CAFEOS_DOLPHIN_START" in fp.read():
                break
    except OSError:
        pass
    time.sleep(0.5)
print(f"[QMP {time.time():.2f}] Dolphin started; waiting 18s for 3D frames...", flush=True)
time.sleep(10.0)
cmd("send-key", {"keys": [{"type": "qcode", "data": "ret"}]})
time.sleep(4.0)
cmd("send-key", {"keys": [{"type": "qcode", "data": "ret"}]})
time.sleep(4.0)
print(f"[QMP {time.time():.2f}] Capturing game screenshot...", flush=True)
if not capture_utm_window(f"{out_dir}/utm-verify-game.png"):
    cmd("screendump", {"filename": f"{out_dir}/utm-verify-game.ppm"})
cmd("send-key", {"keys": [{"type": "qcode", "data": "f1"}]}) # open in-game HOME Menu
time.sleep(1.5)
capture_utm_window(f"{out_dir}/utm-verify-home.png")
click_abs(353, 210) # Wii Menu -> cleanly stop game
time.sleep(2.0)
cmd("system_powerdown")
s.close()
PYEOF

    for _ in $(seq 1 20); do
        pgrep -fl 'qemu-system|QEMULauncher' >/dev/null 2>&1 || break
        sleep 0.5
    done
    kill "$SERIAL_READER_PID" >/dev/null 2>&1 || true
    pkill -f "$PAD_HOST_BIN" >/dev/null 2>&1 || true
    write_config_plist 0
    if command -v sips >/dev/null 2>&1; then
        for f in utm-verify-menu utm-verify-game; do
            [ -f "$OUT_DIR/${f}.ppm" ] && sips -s format png "$OUT_DIR/${f}.ppm" --out "$OUT_DIR/${f}.png" >/dev/null 2>&1 || true
        done
    fi
    echo "[CafeOS UTM Verify] Serial GPU / Dolphin / Pad summary:"
    grep -iE 'CAFEOS_GPU_MODE|CAFEOS_SHELL_READY|CAFEOS_DOLPHIN|CAFEOS_PAD_BRIDGE|Video Info|Vulkan|Physical|Adapter|Swap|OpenGL|GLES|virgl|ANGLE|Error|Failed' "$SERIAL_LOG" || true
    exit 0
fi

ensure_pad_host
build_utm_bundle 0
launch_utm_vm || true
if [ "$UTM_FULLSCREEN" = "1" ]; then
    sleep 2
    osascript -e 'tell application "UTM" to activate' -e 'tell application "System Events" to keystroke "f" using {control down, command down}' >/dev/null 2>&1 || true
fi
echo "[CafeOS UTM] Ready: CafeOS + DualShock host bridge (127.0.0.1:4446)."
