#!/bin/bash
# Build minimal bootable ISO for UTM testing

set -e

echo "🚀 Building CafeOS ISO for UTM..."
echo ""

# Run inside Docker container
docker compose exec cafeos-builder bash -c '
set -e

cd /home/builder/buildroot

# Clean previous config
rm -f .config

# Start with QEMU x86_64 base
make qemu_x86_64_defconfig

# Enable ISO9660 rootfs
echo "BR2_TARGET_ROOTFS_ISO9660=y" >> .config

# Apply config
make olddefconfig

echo ""
echo "⚙️  Configuration complete. Starting build..."
echo "⏱️  This will take 1-2 hours on first run"
echo ""

# Build with all cores
make -j$(nproc)

echo ""
echo "✅ Build complete!"
echo ""
'

echo ""
echo "📁 ISO Location:"
ls -lh .docker-volumes/buildroot-output/images/*.iso* 2>/dev/null || echo "ISO not found in expected location"
echo ""
echo "🚀 To use in UTM:"
echo "1. Open UTM"
echo "2. Create new VM → Other"
echo "3. Select 'CD/DVD Image'"
echo "4. Browse to: .docker-volumes/buildroot-output/images/rootfs.iso9660"
echo "5. Configure: x86_64, 4GB RAM, 4 CPU cores"
echo "6. Boot!"
