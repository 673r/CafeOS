#!/usr/bin/env bash
# Sources MUFO2-isolated tooling environment so zero Docker/Colima/Lima/cache files hit / or ~.

export CAFEOS_ROOT="/Volumes/MUFO2/CafeOS"
export CAFEOS_TOOLING="$CAFEOS_ROOT/.tooling"

export COLIMA_HOME="$CAFEOS_TOOLING/colima"
export LIMA_HOME="$CAFEOS_TOOLING/lima"
export DOCKER_CONFIG="$CAFEOS_TOOLING/docker"
export TMPDIR="$CAFEOS_TOOLING/tmp"
export XDG_CACHE_HOME="$CAFEOS_TOOLING/cache"
export DOCKER_HOST="unix://$COLIMA_HOME/default/docker.sock"

mkdir -p "$COLIMA_HOME" "$LIMA_HOME" "$DOCKER_CONFIG" "$TMPDIR" "$XDG_CACHE_HOME"
