#!/bin/bash
set -e

TARGET_DIR=$1

echo "CafeOS: Running post-build script..."

# Create necessary directories
mkdir -p "${TARGET_DIR}/opt/cafeos"
mkdir -p "${TARGET_DIR}/etc/systemd/system"

# Copy CafeOS Shell binary (will be built separately)
if [ -f "${BR2_EXTERNAL_CAFEOS_PATH}/../src/shell/build/cafeos-shell" ]; then
    cp "${BR2_EXTERNAL_CAFEOS_PATH}/../src/shell/build/cafeos-shell" "${TARGET_DIR}/opt/cafeos/"
    chmod +x "${TARGET_DIR}/opt/cafeos/cafeos-shell"
    echo "CafeOS Shell binary copied"
fi

# Copy Wii U Launcher binary
if [ -f "${BR2_EXTERNAL_CAFEOS_PATH}/../src/wiiu-launcher/build/wiiu-launcher" ]; then
    mkdir -p "${TARGET_DIR}/opt/cafeos/bin"
    cp "${BR2_EXTERNAL_CAFEOS_PATH}/../src/wiiu-launcher/build/wiiu-launcher" "${TARGET_DIR}/opt/cafeos/bin/"
    chmod +x "${TARGET_DIR}/opt/cafeos/bin/wiiu-launcher"
    echo "Wii U Launcher binary copied"
fi

# Create game directories
mkdir -p "${TARGET_DIR}/opt/cafeos/games"
mkdir -p "${TARGET_DIR}/opt/cafeos/games/dlc"
mkdir -p "${TARGET_DIR}/opt/cafeos/games/updates"
mkdir -p "${TARGET_DIR}/home/games"

# Copy systemd service
if [ -f "${BR2_EXTERNAL_CAFEOS_PATH}/../systemd/cafeos-shell.service" ]; then
    cp "${BR2_EXTERNAL_CAFEOS_PATH}/../systemd/cafeos-shell.service" "${TARGET_DIR}/etc/systemd/system/"
    echo "Systemd service installed"
fi

# Enable CafeOS Shell service
ln -sf /etc/systemd/system/cafeos-shell.service "${TARGET_DIR}/etc/systemd/system/multi-user.target.wants/cafeos-shell.service" 2>/dev/null || true

# Disable getty on tty1 (we don't need login prompt)
rm -f "${TARGET_DIR}/etc/systemd/system/getty.target.wants/getty@tty1.service"

# Configure autologin (backup, though we bypass login entirely)
mkdir -p "${TARGET_DIR}/etc/systemd/system/getty@tty1.service.d"
cat > "${TARGET_DIR}/etc/systemd/system/getty@tty1.service.d/autologin.conf" << 'EOF'
[Service]
ExecStart=
ExecStart=-/sbin/agetty --autologin root --noclear %I $TERM
EOF

# Set Qt platform to EGLFS
cat > "${TARGET_DIR}/etc/profile.d/qt-eglfs.sh" << 'EOF'
export QT_QPA_PLATFORM=eglfs
export QT_QPA_EGLFS_ALWAYS_SET_MODE=1
export QT_QPA_EGLFS_KMS_CONFIG=/opt/cafeos/kmsconfig.json
EOF

# Create KMS configuration for Qt EGLFS
cat > "${TARGET_DIR}/opt/cafeos/kmsconfig.json" << 'EOF'
{
  "device": "/dev/dri/card1",
  "outputs": [
    {
      "name": "HDMI1",
      "mode": "1920x1080"
    }
  ]
}
EOF

echo "CafeOS: Post-build completed successfully"
