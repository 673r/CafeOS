#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=scripts/env.sh
source "$SCRIPT_DIR/env.sh"

ARCH="${ARCH:-arm64}"
"$SCRIPT_DIR/colima-up.sh"

IMAGE_TAG="cafeos-builder:${ARCH}"
PLATFORM="linux/${ARCH}"

docker run --rm --privileged \
    --platform "$PLATFORM" \
    -e "TARGET_ARCH=$ARCH" \
    -v "$CAFEOS_ROOT:/workspace" \
    "$IMAGE_TAG" \
    /workspace/os/inject-binaries.sh
