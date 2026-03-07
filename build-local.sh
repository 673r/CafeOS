#!/bin/bash
# CafeOS Local Build Script (without Docker)
# For quick testing on macOS

set -e

echo "🚀 CafeOS Local Build (No Docker)"
echo "=================================="
echo ""
echo "⚠️  WARNING: This is a simplified build for testing only"
echo "    For full build, install Docker Desktop and use 'make utm-iso'"
echo ""

# Check if Buildroot is available
if [ ! -d "buildroot-2023.02" ]; then
    echo "📦 Downloading Buildroot..."
    curl -L https://buildroot.org/downloads/buildroot-2023.02.tar.gz -o buildroot.tar.gz
    tar xzf buildroot.tar.gz
    rm buildroot.tar.gz
    echo "✅ Buildroot downloaded"
fi

cd buildroot-2023.02

echo ""
echo "⚙️  Configuring for x86_64..."
make qemu_x86_64_defconfig

# Add ISO support
echo "BR2_TARGET_ROOTFS_ISO9660=y" >> .config
echo "BR2_TARGET_ROOTFS_ISO9660_BOOT_MENU=\"CafeOS Linux\"" >> .config
echo "BR2_TARGET_ROOTFS_ISO9660_HYBRID=y" >> .config
echo "BR2_TARGET_GRUB2=y" >> .config

# Add Qt6 (if available in this Buildroot version)
echo "BR2_PACKAGE_QT5=y" >> .config 2>/dev/null || echo "Qt6 not available, using Qt5"
echo "BR2_PACKAGE_QT5BASE=y" >> .config 2>/dev/null || true

make olddefconfig

echo ""
echo "🔨 Building (this will take 1-2 hours)..."
echo "    You can monitor progress in another terminal with:"
echo "    tail -f buildroot-2023.02/output/build/build-time.log"
echo ""

# Build with all CPU cores
make -j$(sysctl -n hw.ncpu)

echo ""
echo "✅ Build complete!"
echo ""
echo "📁 ISO image location:"
ls -lh output/images/*.iso9660 2>/dev/null || ls -lh output/images/*.iso 2>/dev/null || echo "No ISO found"
echo ""
echo "🚀 Next steps:"
echo "1. Open UTM"
echo "2. Create new VM with this ISO"
echo "3. Boot and test!"
