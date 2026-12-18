#!/usr/bin/env bash
# Usage: ./build.sh [43|50|70]   (Sunton ESP32-8048S043C, -S050C or -S070C; default 43)
set -eu
cd "$(dirname "$0")"
panel=${1:-43}
case $panel in 43|50|70) ;; *) echo "panel must be 43, 50 or 70" >&2; exit 1;; esac
# The sketch's partitions.csv overrides the scheme below; the scheme only sets the size check.
arduino-cli compile --jobs 8 --build-path "$PWD/build-s3-$panel" \
  --build-property "compiler.cpp.extra_flags=-DHEXDECK_PANEL=$panel" \
  -b "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,FlashMode=qio" firmware/HexDeck
python3 package.py "$panel"
