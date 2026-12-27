#!/usr/bin/env bash
# Seeed Studio 1.47" Touch Display powered by XIAO ESP32-S3 Plus.
set -eu
cd "$(dirname "$0")"
arduino-cli compile --jobs 8 --build-path "${HEX_BUILD:-$PWD}/build-pocket" \
  -b "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=custom,FlashMode=qio,USBMode=hwcdc,CDCOnBoot=cdc" firmware/HexDeck
python3 package.py
