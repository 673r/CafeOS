#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=scripts/env.sh
source "$SCRIPT_DIR/env.sh"

ARCH="${ARCH:-arm64}"
if [ "$ARCH" != "arm64" ] && [ "$ARCH" != "amd64" ]; then
    echo "Unsupported ARCH='$ARCH' (expected arm64 or amd64)" >&2
    exit 1
fi

"$SCRIPT_DIR/colima-up.sh"

IMAGE_TAG="cafeos-builder:${ARCH}"
PLATFORM="linux/${ARCH}"

echo "[CafeOS] Building Docker builder image $IMAGE_TAG ($PLATFORM)..."
docker build \
    --platform "$PLATFORM" \
    --build-arg "TARGETARCH=$ARCH" \
    -t "$IMAGE_TAG" \
    -f "$CAFEOS_ROOT/docker/Dockerfile.builder" \
    "$CAFEOS_ROOT/docker"

echo "[CafeOS] Running OS image build inside Docker ($ARCH)..."
docker run --rm --privileged \
    --platform "$PLATFORM" \
    -e "TARGET_ARCH=$ARCH" \
    -e "DEBIAN_SUITE=${DEBIAN_SUITE:-trixie}" \
    -v "$CAFEOS_ROOT:/workspace" \
    "$IMAGE_TAG" \
    /workspace/os/build-image.sh

colima ssh -- sudo fstrim -av >/dev/null 2>&1 || true

echo "[CafeOS] Build complete. Disk usage:"
df -h /Volumes/MUFO2 /
