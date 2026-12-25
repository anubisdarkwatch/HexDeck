#!/usr/bin/env bash
# Usage: ./build.sh prev3|postv3|all     prev3: board V1.x, postv3: board V2.0
set -eu
cd "$(dirname "$0")"
targets=${1:-all}
[ "$targets" = all ] && targets="prev3 postv3"
for target in $targets; do
  arduino-cli compile --jobs 8 --build-path "${HEX_BUILD:-$PWD}/build-crow-$target" -b "esp32:esp32:esp32p4:ChipVariant=$target,PSRAM=enabled,FlashSize=16M,PartitionScheme=custom,CDCOnBoot=default,FlashMode=dio" firmware/HexDeck
done
[ "$targets" = "prev3 postv3" ] && python3 package.py
