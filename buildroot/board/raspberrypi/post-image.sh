#!/bin/bash
set -e

BOARD_DIR="$(dirname $0)"
GENIMAGE_CFG="${BOARD_DIR}/genimage-raspberrypi4.cfg"
GENIMAGE_TMP="${BUILD_DIR}/genimage.tmp"

# Copy kernel command line
cp "${BOARD_DIR}/cmdline.txt" "${BINARIES_DIR}/"

# Generate SD card image
rm -rf "${GENIMAGE_TMP}"

genimage \
    --rootpath "${TARGET_DIR}" \
    --tmppath "${GENIMAGE_TMP}" \
    --inputpath "${BINARIES_DIR}" \
    --outputpath "${BINARIES_DIR}" \
    --config "${GENIMAGE_CFG}"

echo "CafeOS: SD card image generated at ${BINARIES_DIR}/sdcard.img"
