#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
# shellcheck source=scripts/env.sh
source "$SCRIPT_DIR/env.sh"

if docker info >/dev/null 2>&1; then
  echo "[CafeOS] Docker daemon is already running via $DOCKER_HOST"
else
  echo "[CafeOS] Starting Colima isolated in $COLIMA_HOME ..."
  colima start \
    --cpu 4 \
    --memory 3 \
    --disk 10 \
    --root-disk 6 \
    --vm-type vz \
    --vz-rosetta \
    --mount /Volumes/MUFO2/CafeOS:w \
    --mount-type virtiofs
fi

docker info --format 'Docker Server {{.ServerVersion}} ({{.Architecture}}, {{.OSType}})'
df -h /Volumes/MUFO2 /
