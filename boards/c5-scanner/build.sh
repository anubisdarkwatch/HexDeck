#!/usr/bin/env bash
# Usage: ./build.sh xiao|devkit|tdongle
set -eu
cd "$(dirname "$0")"
target=${1:?xiao, devkit or tdongle}
case $target in
  xiao)    fqbn="esp32:esp32:XIAO_ESP32C5:CDCOnBoot=cdc,PartitionScheme=default_8MB"; flags=-DHEXSCAN_XIAO ;;
  devkit)  fqbn="esp32:esp32:esp32c5:CDCOnBoot=cdc,FlashSize=4M,PartitionScheme=huge_app"; flags=-DHEXSCAN_DEVKIT ;;
  tdongle) fqbn="esp32:esp32:esp32c5:CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=huge_app,PSRAM=enabled"; flags=-DHEXSCAN_TDONGLE ;;
  *) echo "unknown target $target" >&2; exit 1 ;;
esac
arduino-cli compile --jobs 8 --build-path "${HEX_BUILD:-$PWD}/build-c5-$target" \
  --build-property "compiler.cpp.extra_flags=$flags" -b "$fqbn" firmware/HexScanC5
python3 package.py "$target"
