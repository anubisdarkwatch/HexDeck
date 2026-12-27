#!/usr/bin/env bash
# Seeed Studio reTerminal Sticky (ESP32-S3, e-paper).
set -eu
cd "$(dirname "$0")"
# The flash holds 32 MB. The firmware uses the first 16 MB, laid out as on the other boards.
arduino-cli compile --jobs 8 --build-path "${HEX_BUILD:-$PWD}/build-sticky" \
  -b "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=custom,FlashMode=qio" firmware/HexDeck
python3 package.py
