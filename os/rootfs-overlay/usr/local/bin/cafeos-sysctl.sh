#!/usr/bin/env bash
set -u

cmd="${1:-}"
case "$cmd" in
    net-status)
        if command -v nmcli >/dev/null 2>&1; then
            timeout 2 nmcli -t -f DEVICE,TYPE,STATE,CONNECTION dev status </dev/null 2>/dev/null | head -n 3 | tr '\n' ' ' || true
        fi
        ;;
    ip-addr)
        ip -4 -br addr show scope global 2>/dev/null | awk '{print $3}' | head -n 1 || true
        ;;
    wifi-scan)
        if command -v nmcli >/dev/null 2>&1; then
            timeout 5 nmcli -t -f SSID,SIGNAL,SECURITY dev wifi list --rescan yes </dev/null 2>/dev/null | head -n 16 || true
        fi
        ;;
    wifi-connect)
        ssid="${2:-}"
        psk="${3:-}"
        if [ -n "$ssid" ] && command -v nmcli >/dev/null 2>&1; then
            if [ -n "$psk" ]; then
                sudo /usr/bin/nmcli dev wifi connect "$ssid" password "$psk"
            else
                sudo /usr/bin/nmcli dev wifi connect "$ssid"
            fi
        else
            exit 1
        fi
        ;;
    bt-status)
        if [ -z "$(ls -A /sys/class/bluetooth 2>/dev/null)" ]; then
            echo "No Bluetooth adapter (QEMU / Wired Mode)"
        elif command -v bluetoothctl >/dev/null 2>&1; then
            if timeout 1 bluetoothctl show </dev/null 2>/dev/null | grep -q "Powered: yes"; then
                echo "Bluetooth Ready (Powered ON)"
            else
                echo "Bluetooth Adapter Standby"
            fi
        fi
        ;;
    bt-scan)
        if command -v bluetoothctl >/dev/null 2>&1; then
            sudo timeout 2 /usr/bin/bluetoothctl power on </dev/null >/dev/null 2>&1 || true
            timeout 10 sudo /usr/bin/bluetoothctl scan on </dev/null >/dev/null 2>&1 &
            echo "Scanning for Wii Remotes (10s)..."
        else
            exit 1
        fi
        ;;
    vol-get)
        if command -v wpctl >/dev/null 2>&1; then
            timeout 2 wpctl get-volume @DEFAULT_AUDIO_SINK@ </dev/null 2>/dev/null | awk '{printf "%d\n", $2 * 100}' || echo 75
        elif command -v amixer >/dev/null 2>&1; then
            timeout 2 amixer sget Master </dev/null 2>/dev/null | awk -F'[][]' '/%/ {gsub(/%/,"",$2); print $2; exit}' || echo 75
        else
            echo 75
        fi
        ;;
    vol-set)
        pct="${2:-75}"
        if command -v wpctl >/dev/null 2>&1; then
            timeout 2 wpctl set-volume @DEFAULT_AUDIO_SINK@ "${pct}%" </dev/null >/dev/null 2>&1 || true
        fi
        if command -v amixer >/dev/null 2>&1; then
            timeout 2 amixer sset Master "${pct}%" </dev/null >/dev/null 2>&1 || true
        fi
        ;;
    reboot)
        sudo /usr/bin/systemctl reboot
        ;;
    poweroff)
        sudo /usr/bin/systemctl poweroff
        ;;
    *)
        echo "Usage: $0 {net-status|ip-addr|wifi-scan|wifi-connect|bt-status|bt-scan|vol-get|vol-set|reboot|poweroff}" >&2
        exit 2
        ;;
esac
