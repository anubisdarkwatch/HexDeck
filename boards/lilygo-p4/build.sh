#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
for target in prev3 postv3; do
  arduino-cli compile --jobs 8 --build-path "$PWD/build-$target" -b "esp32:esp32:esp32p4:ChipVariant=$target,PSRAM=enabled,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,USBMode=hwcdc,CDCOnBoot=cdc,FlashMode=dio" firmware/HexDeck
done
python3 package.py
