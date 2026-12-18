#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
# The sketch's partitions.csv overrides the scheme below; the scheme only sets the size check.
arduino-cli compile --jobs 8 --build-path "$PWD/build-s3" -b "esp32:esp32:esp32s3:PSRAM=opi,FlashSize=16M,PartitionScheme=app3M_fat9M_16MB,FlashMode=qio" firmware/HexDeck
python3 package.py
