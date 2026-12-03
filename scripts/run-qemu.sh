#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=scripts/env.sh
source "$SCRIPT_DIR/env.sh"

ARCH="${ARCH:-arm64}"
OUT_DIR="$CAFEOS_ROOT/build/out/$ARCH"
GAMES_DIR="$CAFEOS_ROOT/games"
mkdir -p "$GAMES_DIR"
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
QEMU_SMP="${QEMU_SMP:-$DEFAULT_SMP}"
QEMU_MEM="${QEMU_MEM:-4096}"
HEADLESS_VERIFY=0
NAND_VERIFY=0
UEFI_MODE=0

for arg in "$@"; do
    case "$arg" in
        --headless-verify) HEADLESS_VERIFY=1 ;;
        --nand-verify) HEADLESS_VERIFY=1; NAND_VERIFY=1 ;;
        --uefi) UEFI_MODE=1 ;;
        *)
            echo "Unknown option: $arg" >&2
            echo "Usage: $0 [--headless-verify] [--nand-verify] [--uefi]" >&2
            exit 2
            ;;
    esac
done

if [ ! -d "$OUT_DIR" ]; then
    echo "Missing build output in $OUT_DIR. Run ./scripts/build-os.sh first." >&2
    exit 1
fi

PAD_HOST_SRC="$CAFEOS_ROOT/tools/cafeos-pad-host.swift"
PAD_HOST_BIN="$OUT_DIR/cafeos-pad-host"
PAD_HOST_LOG="$OUT_DIR/qemu-pad-host.log"

ensure_pad_host() {
    if [ ! -f "$PAD_HOST_SRC" ]; then
        return 0
    fi
    if ! command -v swiftc >/dev/null 2>&1; then
        echo "[CafeOS QEMU] WARN: swiftc not found; skipping host DualShock bridge." >&2
        return 0
    fi
    if [ ! -x "$PAD_HOST_BIN" ] || [ "$PAD_HOST_SRC" -nt "$PAD_HOST_BIN" ]; then
        echo "[CafeOS QEMU] Compiling cafeos-pad-host..."
        swiftc -O -framework GameController -framework Foundation -o "$PAD_HOST_BIN" "$PAD_HOST_SRC"
    fi
    pkill -f "$PAD_HOST_BIN" >/dev/null 2>&1 || true
    nohup "$PAD_HOST_BIN" >"$PAD_HOST_LOG" 2>&1 &
    sleep 0.3
}

run_qmp_verify() {
    local qmp_sock="$1"
    local serial_log="$2"
    local boot_ppm="$OUT_DIR/verify-boot.ppm"
    local menu_ppm="$OUT_DIR/verify-menu.ppm"
    local preview_ppm="$OUT_DIR/verify-preview.ppm"
    local shop_ppm="$OUT_DIR/verify-shop.ppm"
    local options_ppm="$OUT_DIR/verify-options.ppm"
    local datamgmt_ppm="$OUT_DIR/verify-datamgmt.ppm"
    local library_ppm="$OUT_DIR/verify-library.ppm"
    local settings_ppm="$OUT_DIR/verify-settings.ppm"
    local home_ppm="$OUT_DIR/verify-home.ppm"
    local game_ppm="$OUT_DIR/verify-game.ppm"
    local ingame_home_ppm="$OUT_DIR/verify-ingame-home.ppm"
    local return_menu_ppm="$OUT_DIR/verify-return-menu.ppm"

    echo "[CafeOS Verify] Waiting for CAFEOS_SHELL_READY on serial log..."
    local deadline=$((SECONDS + 75))
    while [ $SECONDS -lt $deadline ]; do
        if grep -q "CAFEOS_SHELL_READY" "$serial_log" 2>/dev/null; then
            echo "[CafeOS Verify] CAFEOS_SHELL_READY detected!"
            break
        fi
        sleep 1
    done

    if ! grep -q "CAFEOS_SHELL_READY" "$serial_log" 2>/dev/null; then
        echo "[CafeOS Verify] ERROR: Timed out waiting for CAFEOS_SHELL_READY" >&2
        tail -n 60 "$serial_log" >&2 || true
        return 1
    fi

    sleep 2
    python3 - "$qmp_sock" "$OUT_DIR" "$boot_ppm" "$menu_ppm" "$preview_ppm" "$shop_ppm" "$options_ppm" "$datamgmt_ppm" "$library_ppm" "$settings_ppm" "$home_ppm" "$game_ppm" "$ingame_home_ppm" "$return_menu_ppm" <<'PYEOF'
import json, socket, sys, time

sock_path, out_dir, boot_ppm, menu_ppm, preview_ppm, shop_ppm, options_ppm, datamgmt_ppm, library_ppm, settings_ppm, home_ppm, game_ppm, ingame_home_ppm, return_menu_ppm = sys.argv[1:15]

s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
s.settimeout(10)
s.connect(sock_path)

def recv_msg():
    buf = b""
    while True:
        chunk = s.recv(4096)
        if not chunk:
            break
        buf += chunk
        if b"\n" in buf:
            lines = buf.splitlines()
            for line in lines:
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
    # usb-tablet uses 0..32767 absolute coordinates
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

recv_msg()
cmd("qmp_capabilities")

# Out-of-the-Box Nintendo Wii Setup Flow (fresh console first boot)
cmd("screendump", {"filename": f"{out_dir}/verify-setup-welcome.ppm"})
time.sleep(0.3)
cmd("send-key", {"keys": [{"type": "qcode", "data": "ret"}]}) # Step 0 -> Step 1 intro
time.sleep(1.7) # auto-advance Step 1 -> Step 2 Language
move_abs(640, 173)
time.sleep(0.25)
cmd("screendump", {"filename": f"{out_dir}/verify-setup-lang.ppm"})
click_abs(1033, 643) # Language Confirm -> Step 3 Sensor Bar
time.sleep(0.35)
move_abs(640, 258)
time.sleep(0.2)
cmd("screendump", {"filename": f"{out_dir}/verify-setup-sensor.ppm"})
click_abs(1033, 643) # Sensor Bar Confirm -> Step 4 Date
time.sleep(0.35)
move_abs(640, 228)
time.sleep(0.2)
cmd("screendump", {"filename": f"{out_dir}/verify-setup-date.ppm"})
click_abs(1033, 643) # Date Confirm -> Step 5 Time
time.sleep(0.35)
click_abs(1033, 643) # Time Confirm -> Step 6 Widescreen
time.sleep(0.35)
click_abs(1033, 643) # Widescreen Confirm -> opens 16:9 modal
time.sleep(0.35)
click_abs(640, 495) # Widescreen Modal OK -> Step 7 Nickname
time.sleep(0.35)
click_abs(640, 330) # Open 4K Wii QWERTY Keyboard
time.sleep(0.35)
move_abs(500, 312)
time.sleep(0.2)
cmd("screendump", {"filename": f"{out_dir}/verify-setup-keyboard.ppm"})
click_abs(1026, 647) # Keyboard OK -> close keyboard
time.sleep(0.35)
click_abs(1033, 643) # Nickname Confirm -> Step 8 Country
time.sleep(0.35)
click_abs(1033, 643) # Country OK -> Step 9 Parental Controls
time.sleep(0.35)
click_abs(960, 643) # Parental No -> Step 10 Burn-in Reduction
time.sleep(0.35)
move_abs(640, 643)
time.sleep(0.2)
cmd("screendump", {"filename": f"{out_dir}/verify-setup-burnin.ppm"})
click_abs(640, 643) # Burn-in OK -> Health & Safety Screen
time.sleep(0.9)

cmd("screendump", {"filename": boot_ppm})
time.sleep(0.4)
cmd("send-key", {"keys": [{"type": "qcode", "data": "ret"}]})
time.sleep(2.4)
move_abs(640, 390)
time.sleep(0.5)
cmd("screendump", {"filename": menu_ppm})
time.sleep(0.3)
click_abs(234, 128) # Disc Channel (Slot 0)
time.sleep(0.9)
move_abs(640, 390)
time.sleep(0.3)
cmd("screendump", {"filename": preview_ppm})
time.sleep(0.3)
cmd("send-key", {"keys": [{"type": "qcode", "data": "esc"}]})
time.sleep(0.9)
click_abs(1050, 128) # Wii Shop Channel (Slot 3)
time.sleep(0.9)
click_abs(860, 622) # Start -> Wii Shop Channel
time.sleep(0.7)
cmd("screendump", {"filename": shop_ppm})
time.sleep(0.3)
cmd("send-key", {"keys": [{"type": "qcode", "data": "esc"}]})
time.sleep(0.7)
cmd("send-key", {"keys": [{"type": "qcode", "data": "o"}]})
time.sleep(0.7)
cmd("screendump", {"filename": options_ppm})
time.sleep(0.25)
click_abs(352, 334) # Data Management
time.sleep(0.6)
move_abs(640, 390)
time.sleep(0.25)
cmd("screendump", {"filename": datamgmt_ppm})
time.sleep(0.25)
click_abs(264, 292) # Channels / Games -> Game Library
time.sleep(0.6)
click_abs(1064, 641) # Rescan USB -> triggers Wii notification toast!
time.sleep(0.35)
move_abs(640, 390)
time.sleep(0.15)
cmd("screendump", {"filename": library_ppm})
time.sleep(0.25)
click_abs(274, 641) # Back -> Grid
time.sleep(0.5)
cmd("send-key", {"keys": [{"type": "qcode", "data": "o"}]})
time.sleep(0.6)
click_abs(928, 334) # Wii Settings
time.sleep(0.7)
move_abs(640, 168) # Hover row 0 ("System & CafeOS IPC") to verify periwinkle highlight!
time.sleep(0.2)
cmd("screendump", {"filename": settings_ppm})
time.sleep(0.3)
cmd("send-key", {"keys": [{"type": "qcode", "data": "esc"}]})
time.sleep(0.5)
cmd("send-key", {"keys": [{"type": "qcode", "data": "esc"}]})
time.sleep(0.6)
cmd("send-key", {"keys": [{"type": "qcode", "data": "h"}]})
time.sleep(0.7)
move_abs(910, 460)
time.sleep(0.25)
cmd("screendump", {"filename": home_ppm})
time.sleep(0.3)
cmd("send-key", {"keys": [{"type": "qcode", "data": "esc"}]})
time.sleep(0.6)
click_abs(234, 128) # Disc Channel preview
time.sleep(0.9)
click_abs(860, 622) # Disc Channel Start -> should open Game Library
time.sleep(0.8)
click_abs(274, 641) # Back -> Grid
time.sleep(0.6)
click_abs(234, 432) # Slot 8 (Row 2 Col 0) -> Mario Kart Wii preview
time.sleep(0.9)
click_abs(860, 622) # Start button -> launch Mario Kart Wii
time.sleep(10.0)
for _ in range(3):
    cmd("send-key", {"keys": [{"type": "qcode", "data": "ret"}]})
    time.sleep(0.4)
    click_abs(640, 360)
    time.sleep(3.5)
time.sleep(2.0)
cmd("screendump", {"filename": game_ppm})
time.sleep(0.3)
cmd("send-key", {"keys": [{"type": "qcode", "data": "esc"}]}) # In-game Esc goes to game pause (does NOT exit/crash game!)
time.sleep(2.0)
cmd("input-send-event", {"events": [{"type": "btn", "data": {"down": True, "button": "middle"}}]})
time.sleep(0.1)
cmd("input-send-event", {"events": [{"type": "btn", "data": {"down": False, "button": "middle"}}]}) # Middle click -> CafeOS HOME Menu!
time.sleep(1.5)
cmd("screendump", {"filename": ingame_home_ppm})
time.sleep(0.3)
click_abs(1124, 56) # Close -> resume Dolphin game
time.sleep(1.5)
cmd("send-key", {"keys": [{"type": "qcode", "data": "f1"}]}) # Re-open in-game HOME Menu via F1
time.sleep(1.5)
click_abs(353, 210) # Wii Menu -> cleanly stop game & return to shell
time.sleep(2.0)
cmd("screendump", {"filename": return_menu_ppm})
time.sleep(0.3)
cmd("system_powerdown")
s.close()
PYEOF

    if command -v sips >/dev/null 2>&1; then
        for f in verify-setup-welcome verify-setup-lang verify-setup-sensor verify-setup-date verify-setup-keyboard verify-setup-burnin verify-boot verify-menu verify-preview verify-shop verify-options verify-datamgmt verify-library verify-settings verify-home verify-game verify-ingame-home verify-return-menu; do
            [ -f "$OUT_DIR/${f}.ppm" ] && sips -s format png "$OUT_DIR/${f}.ppm" --out "$OUT_DIR/${f}.png" >/dev/null 2>&1 || true
        done
    fi
    echo "[CafeOS Verify] Screenshots saved in $OUT_DIR"
    ls -lh "$OUT_DIR"/verify-*
}

run_qmp_nand_verify() {
    local qmp_sock="$1"
    local serial_log="$2"

    echo "[CafeOS NAND Verify] Waiting for CAFEOS_PURE_NAND_BOOT=1 and CAFEOS_DOLPHIN_START mode=nand..."
    local deadline=$((SECONDS + 90))
    local seen_pure=0 seen_dolphin=0
    while [ $SECONDS -lt $deadline ]; do
        grep -qE "CAFEOS_PURE_NAND_BOOT=1|CAFEOS_AUTOBOOT_REAL_NAND" "$serial_log" 2>/dev/null && seen_pure=1
        grep -q "CAFEOS_DOLPHIN_START mode=nand" "$serial_log" 2>/dev/null && seen_dolphin=1
        if [ "$seen_pure" -eq 1 ] && [ "$seen_dolphin" -eq 1 ]; then
            echo "[CafeOS NAND Verify] Pure NAND auto-boot detected!"
            break
        fi
        sleep 1
    done

    if [ "$seen_dolphin" -ne 1 ]; then
        echo "[CafeOS NAND Verify] ERROR: Timed out waiting for CAFEOS_DOLPHIN_START mode=nand (pure=$seen_pure)" >&2
        tail -n 60 "$serial_log" >&2 || true
        return 1
    fi

    if grep -q "CAFEOS_SHELL_READY" "$serial_log" 2>/dev/null; then
        echo "[CafeOS NAND Verify] ERROR: Legacy cafeos-shell started during Pure NAND boot!" >&2
        return 1
    fi
    grep -m1 "CAFEOS_DOLPHIN_START" "$serial_log" || true

    echo "[CafeOS NAND Verify] Waiting 14s for Wii System Menu 4.3E boot..."
    sleep 14
    python3 - "$qmp_sock" "$OUT_DIR" <<'PYEOF'
import json, socket, sys, time

sock_path, out_dir = sys.argv[1:3]
s = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
s.settimeout(10)
s.connect(sock_path)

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
    time.sleep(0.5)
    cmd("input-send-event", {"events": [{"type": "btn", "data": {"down": True, "button": "left"}}]})
    time.sleep(0.4)
    cmd("input-send-event", {"events": [{"type": "btn", "data": {"down": False, "button": "left"}}]})

recv_msg()
cmd("qmp_capabilities")

cmd("screendump", {"filename": f"{out_dir}/verify-nand-1-health.ppm"})
time.sleep(0.3)

# Pass Health & Safety screen -> wait 16s for full Wii System Menu 4.3E fade-in on CPU llvmpipe
cmd("send-key", {"keys": [{"type": "qcode", "data": "ret"}]})
time.sleep(0.3)
click_abs(640, 360)
time.sleep(16.0)

move_abs(640, 360)
time.sleep(0.6)
cmd("screendump", {"filename": f"{out_dir}/verify-nand-2-menu.ppm"})
time.sleep(0.3)

# Hover Mii Channel (Slot 1, top row 2nd tile) and press A (Click + Return)
move_abs(495, 195)
time.sleep(1.5)
click_abs(495, 195)
cmd("send-key", {"keys": [{"type": "qcode", "data": "ret"}]})
time.sleep(7.0)
cmd("screendump", {"filename": f"{out_dir}/verify-nand-3-action.ppm"})
time.sleep(0.3)

# Hover Start button on Mii Channel banner and press A -> verify real Mii Channel boots!
move_abs(860, 610)
time.sleep(1.5)
click_abs(860, 610)
cmd("send-key", {"keys": [{"type": "qcode", "data": "ret"}]})
time.sleep(16.0)
cmd("screendump", {"filename": f"{out_dir}/verify-nand-4-wiihome.ppm"})
time.sleep(0.3)

# Open Real Nintendo Wii HOME Menu via F2
cmd("send-key", {"keys": [{"type": "qcode", "data": "f2"}]})
time.sleep(2.5)
cmd("screendump", {"filename": f"{out_dir}/verify-nand-5-wiihome-menu.ppm"})
time.sleep(0.3)

cmd("system_powerdown")
s.close()
PYEOF

    if command -v sips >/dev/null 2>&1; then
        for f in verify-nand-1-health verify-nand-2-menu verify-nand-3-action verify-nand-4-wiihome verify-nand-5-wiihome-menu; do
            [ -f "$OUT_DIR/${f}.ppm" ] && sips -s format png "$OUT_DIR/${f}.ppm" --out "$OUT_DIR/${f}.png" >/dev/null 2>&1 || true
        done
    fi
    echo "[CafeOS NAND Verify] Screenshots saved in $OUT_DIR"
    ls -lh "$OUT_DIR"/verify-nand-* 2>/dev/null || true
}

if [ "$ARCH" = "arm64" ]; then
    QEMU_BIN="qemu-system-aarch64"
    VMLINUZ="$OUT_DIR/vmlinuz"
    INITRD="$OUT_DIR/initrd.img"
    ROOTFS="$OUT_DIR/rootfs.ext4"
    DISK_IMG="$OUT_DIR/cafeos-arm64.img"

    if [ "$HEADLESS_VERIFY" -eq 1 ]; then
        QMP_SOCK="$CAFEOS_TOOLING/tmp/cafeos-qmp.sock"
        SERIAL_LOG="$OUT_DIR/verify-serial.log"
        rm -f "$QMP_SOCK" "$SERIAL_LOG" "$OUT_DIR"/verify-*.ppm "$OUT_DIR"/verify-*.png
        ensure_pad_host

        "$QEMU_BIN" \
            -machine virt,highmem=on \
            -accel hvf \
            -cpu host \
            -m "$QEMU_MEM" \
            -smp "$QEMU_SMP" \
            -kernel "$VMLINUZ" \
            -initrd "$INITRD" \
            -append "root=LABEL=CAFEOS_ROOT rw loglevel=4 vt.global_cursor_default=0 console=ttyAMA0 systemd.journald.forward_to_console=1" \
            -drive "file=$ROOTFS,if=virtio,format=raw" \
            -virtfs "local,path=$GAMES_DIR,mount_tag=cafeos_games,security_model=none,readonly=on" \
            -device virtio-gpu-pci,xres=1280,yres=720 \
            -display none \
            -device qemu-xhci \
            -device usb-kbd \
            -device usb-tablet \
            -audiodev none,id=snd0 \
            -device virtio-sound-pci,audiodev=snd0 \
            -netdev user,id=net0 \
            -device virtio-net-pci,netdev=net0 \
            -serial "file:$SERIAL_LOG" \
            -qmp "unix:$QMP_SOCK,server=on,wait=off" \
            -no-reboot &
        QEMU_PID=$!

        if [ "$NAND_VERIFY" -eq 1 ]; then
            if ! run_qmp_nand_verify "$QMP_SOCK" "$SERIAL_LOG"; then
                kill "$QEMU_PID" >/dev/null 2>&1 || true
                wait "$QEMU_PID" >/dev/null 2>&1 || true
                pkill -f "$PAD_HOST_BIN" >/dev/null 2>&1 || true
                exit 1
            fi
        else
            if ! run_qmp_verify "$QMP_SOCK" "$SERIAL_LOG"; then
                kill "$QEMU_PID" >/dev/null 2>&1 || true
                wait "$QEMU_PID" >/dev/null 2>&1 || true
                pkill -f "$PAD_HOST_BIN" >/dev/null 2>&1 || true
                exit 1
            fi
        fi
        for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16; do
            if ! kill -0 "$QEMU_PID" >/dev/null 2>&1; then
                break
            fi
            sleep 0.5
        done
        if kill -0 "$QEMU_PID" >/dev/null 2>&1; then
            kill "$QEMU_PID" >/dev/null 2>&1 || true
        fi
        wait "$QEMU_PID" >/dev/null 2>&1 || true
        pkill -f "$PAD_HOST_BIN" >/dev/null 2>&1 || true
        echo "[CafeOS Verify] Pad / Dolphin serial summary:"
        grep -iE 'CAFEOS_PAD_BRIDGE|CAFEOS_SHELL_READY|CAFEOS_DOLPHIN|CAFEOS_GAME_|pad=' "$SERIAL_LOG" || true
        echo "[CafeOS Verify] Host pad daemon log:"
        cat "$PAD_HOST_LOG" 2>/dev/null || true
        exit 0
    fi

    ensure_pad_host

    if [ "$UEFI_MODE" -eq 1 ]; then
        exec "$QEMU_BIN" \
            -machine virt,highmem=on \
            -accel hvf \
            -cpu host \
            -m "$QEMU_MEM" \
            -smp "$QEMU_SMP" \
            -bios /opt/homebrew/share/qemu/edk2-aarch64-code.fd \
            -drive "file=$DISK_IMG,if=virtio,format=raw" \
            -virtfs "local,path=$GAMES_DIR,mount_tag=cafeos_games,security_model=none,readonly=on" \
            -device virtio-gpu-pci,xres=1280,yres=720 \
            -display cocoa,show-cursor=off \
            -device qemu-xhci \
            -device usb-kbd \
            -device usb-tablet \
            -audiodev coreaudio,id=snd0 \
            -device virtio-sound-pci,audiodev=snd0 \
            -netdev user,id=net0 \
            -device virtio-net-pci,netdev=net0
    else
        exec "$QEMU_BIN" \
            -machine virt,highmem=on \
            -accel hvf \
            -cpu host \
            -m "$QEMU_MEM" \
            -smp "$QEMU_SMP" \
            -kernel "$VMLINUZ" \
            -initrd "$INITRD" \
            -append "root=LABEL=CAFEOS_ROOT rw quiet loglevel=3 vt.global_cursor_default=0 console=ttyAMA0" \
            -drive "file=$ROOTFS,if=virtio,format=raw" \
            -virtfs "local,path=$GAMES_DIR,mount_tag=cafeos_games,security_model=none,readonly=on" \
            -device virtio-gpu-pci,xres=1280,yres=720 \
            -display cocoa,show-cursor=off \
            -device qemu-xhci \
            -device usb-kbd \
            -device usb-tablet \
            -audiodev coreaudio,id=snd0 \
            -device virtio-sound-pci,audiodev=snd0 \
            -netdev user,id=net0 \
            -device virtio-net-pci,netdev=net0
    fi
else
    DISK_IMG="$OUT_DIR/cafeos-amd64.img"
    exec qemu-system-x86_64 \
        -machine q35 \
        -m "$QEMU_MEM" \
        -smp "$QEMU_SMP" \
        -bios /opt/homebrew/share/qemu/edk2-x86_64-code.fd \
        -drive "file=$DISK_IMG,if=virtio,format=raw" \
        -virtfs "local,path=$GAMES_DIR,mount_tag=cafeos_games,security_model=none,readonly=on" \
        -device virtio-gpu-pci,xres=1280,yres=720 \
        -display cocoa,show-cursor=off \
        -device qemu-xhci \
        -device usb-kbd \
        -device usb-tablet \
        -audiodev coreaudio,id=snd0 \
        -device virtio-sound-pci,audiodev=snd0 \
        -netdev user,id=net0 \
        -device virtio-net-pci,netdev=net0
fi
