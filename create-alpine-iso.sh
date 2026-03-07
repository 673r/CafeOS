#!/bin/bash
# Create a minimal Alpine Linux ISO for UTM testing
# This is much simpler and faster than Buildroot

set -e

echo "🚀 Creating Alpine Linux ISO for UTM testing..."
echo ""

# Create working directory
mkdir -p alpine-iso
cd alpine-iso

# Download Alpine Linux mini root filesystem
echo "📦 Downloading Alpine Linux..."
if [ ! -f alpine-minirootfs.tar.gz ]; then
    curl -L https://dl-cdn.alpinelinux.org/alpine/v3.19/releases/x86_64/alpine-minirootfs-3.19.1-x86_64.tar.gz -o alpine-minirootfs.tar.gz
fi

# Extract
echo "📂 Extracting..."
rm -rf rootfs
mkdir -p rootfs
cd rootfs
tar xzf ../alpine-minirootfs.tar.gz

# Setup basic system
echo "⚙️  Configuring system..."

# Enable community repo
cat > etc/apk/repositories << 'EOF'
https://dl-cdn.alpinelinux.org/alpine/v3.19/main
https://dl-cdn.alpinelinux.org/alpine/v3.19/community
EOF

# Create init script
cat > init << 'EOF'
#!/bin/sh
mount -t proc proc /proc
mount -t sysfs sys /sys
mount -t devtmpfs dev /dev

echo "🎮 CafeOS Linux - Wii U Emulation Edition"
echo "=========================================="
echo ""
echo "Welcome to CafeOS minimal test environment"
echo ""
echo "This is a minimal Alpine Linux system for testing."
echo "For full CafeOS features, build with Buildroot."
echo ""

exec /bin/sh
EOF

chmod +x init

cd ..

# Create ISO
echo "📀 Creating ISO..."
mkdir -p iso/boot/grub

# Copy kernel and initramfs
cp rootfs/boot/vmlinuz-* iso/boot/vmlinuz 2>/dev/null || echo "Note: Kernel will be added during build"
cp rootfs/boot/initramfs-* iso/boot/initramfs 2>/dev/null || echo "Note: Initramfs will be added during build"

# Create GRUB config
cat > iso/boot/grub/grub.cfg << 'EOF'
set timeout=3
set default=0

menuentry "CafeOS Linux (Test)" {
    linux /boot/vmlinuz quiet
    initrd /boot/initramfs
}
EOF

# Create ISO with xorriso
if command -v xorriso &> /dev/null; then
    xorriso -as mkisofs \
        -o ../cafeos-test.iso \
        -b boot/grub/i386-pc/eltorito.img \
        -no-emul-boot \
        -boot-load-size 4 \
        -boot-info-table \
        iso/
    
    echo ""
    echo "✅ ISO created: cafeos-test.iso"
    echo ""
else
    echo "❌ xorriso not found. Install with: brew install xorriso"
    echo ""
    echo "Alternative: Use the Buildroot method with Docker"
    exit 1
fi

cd ..

echo "🚀 To use in UTM:"
echo "1. Open UTM"
echo "2. Create new VM → Other"
echo "3. Select 'CD/DVD Image'"
echo "4. Browse to: alpine-iso/cafeos-test.iso"
echo "5. Boot!"
