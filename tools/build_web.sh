#!/bin/bash
# Rebuilds everything the web installer serves:
#   1. compiles and exports the firmware (needs arduino-cli; or use the Arduino IDE: Sketch > Export Compiled Binary)
#   2. web/firmware/*.bin + web/manifest.json (the four parts, flashed at their own offsets: the NVS is skipped so
#      updating keeps the save), and web/packs/* (one sprite pack per region + the optional music pack)
# The merged image is NOT used by the installer: merge-bin fills the NVS gap 0x9000-0xE000 with 0xFF and every update
# would wipe the pet, the party and the profile (#30).
# Usage: bash tools/build_web.sh ["Plus 1.0"]
set -e
cd "$(dirname "$0")/.."
FQBN="esp32:esp32:esp32s3:CDCOnBoot=cdc,FlashSize=16M,PSRAM=opi,PartitionScheme=app3M_fat9M_16MB"

if command -v arduino-cli >/dev/null 2>&1; then
  echo "Compiling..."
  arduino-cli compile --fqbn "$FQBN" --export-binaries .
else
  echo "arduino-cli not found: using the binaries already exported from the Arduino IDE (build/)"
fi

python3 tools/build_web.py --version "${1:-Plus 1.0}"
