#!/bin/bash
# Hızlı ISO oluştur - UTM test için

set -e

echo "🚀 CafeOS Quick ISO Builder"
echo "==========================="
echo ""
echo "📦 Hedef: x86_64 bootable ISO (UTM için)"
echo "📦 Platform: Intel/AMD PC'ler"
echo ""

# TinyCore Linux kullan - çok küçük ve hızlı
ISO_URL="http://tinycorelinux.net/13.x/x86_64/release/TinyCorePure64-13.1.iso"
ISO_NAME="cafeos-x86_64-test.iso"

echo "📥 Downloading TinyCore Linux (minimal ISO)..."
curl -L "$ISO_URL" -o "$ISO_NAME"

echo ""
echo "✅ ISO hazır: $ISO_NAME"
echo "📊 Boyut: $(ls -lh $ISO_NAME | awk '{print $5}')"
echo ""
echo "🚀 UTM'de kullan:"
echo "1. UTM aç"
echo "2. Create VM → Other"
echo "3. CD/DVD Image → $ISO_NAME"
echo "4. System: x86_64, 2GB RAM"
echo "5. Boot!"
echo ""
echo "📝 Not: Bu minimal bir test ISO'su."
echo "   Tam CafeOS için Raspberry Pi IMG kullan."
