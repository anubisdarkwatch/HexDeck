#!/usr/bin/env bash
# Builds the ESP32-H2 module's firmware and writes its installer image.
set -eu
cd "$(dirname "$0")"
arduino-cli compile --jobs 8 --build-path "${HEX_BUILD:-$PWD}/build-h2" \
  -b "esp32:esp32:esp32h2:CDCOnBoot=cdc,FlashSize=4M,PartitionScheme=huge_app" firmware/HexRadioH2
python3 package.py
