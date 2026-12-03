#!/usr/bin/env bash
# Sources workspace-isolated tooling environment so zero Docker/Colima/Lima/cache files hit / or ~.

if [ -n "${BASH_VERSION:-}" ]; then
    _cafeos_env_src="${BASH_SOURCE[0]}"
elif [ -n "${ZSH_VERSION:-}" ]; then
    _cafeos_env_src="${(%):-%N}"
else
    _cafeos_env_src="$0"
fi
CAFEOS_ROOT="${CAFEOS_ROOT:-$(cd "$(dirname "$_cafeos_env_src")/.." && pwd)}"
export CAFEOS_ROOT
export CAFEOS_TOOLING="$CAFEOS_ROOT/.tooling"

export COLIMA_HOME="$CAFEOS_TOOLING/colima"
export LIMA_HOME="$CAFEOS_TOOLING/lima"
export DOCKER_CONFIG="$CAFEOS_TOOLING/docker"
export TMPDIR="$CAFEOS_TOOLING/tmp"
export XDG_CACHE_HOME="$CAFEOS_TOOLING/cache"
export DOCKER_HOST="unix://$COLIMA_HOME/default/docker.sock"

mkdir -p "$COLIMA_HOME" "$LIMA_HOME" "$DOCKER_CONFIG" "$TMPDIR" "$XDG_CACHE_HOME"
