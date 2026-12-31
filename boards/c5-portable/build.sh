#!/usr/bin/env bash
# Usage: ./build.sh devkit|xiao|tdongle. The browser app is built in already: app/build.sh.
set -eu
cd "$(dirname "$0")"
target=${1:?devkit, xiao or tdongle}
case $target in
  xiao)   fqbn="esp32:esp32:XIAO_ESP32C5:CDCOnBoot=cdc,PartitionScheme=default_8MB"; flags="-DHEXPORTABLE_XIAO -DHEXDECK_LINK_AIR" ;;
  devkit) fqbn="esp32:esp32:esp32c5:CDCOnBoot=cdc,FlashSize=4M,PartitionScheme=huge_app"; flags="-DHEXDECK_LINK_AIR" ;;
  tdongle) fqbn="esp32:esp32:esp32c5:CDCOnBoot=cdc,FlashSize=16M,PartitionScheme=huge_app,PSRAM=enabled"; flags="-DHEXPORTABLE_TDONGLE -DHEXDECK_LINK_AIR" ;;
  *) echo "unknown target $target" >&2; exit 1 ;;
esac
arduino-cli compile --jobs 8 --build-path "${HEX_BUILD:-$PWD}/build-portable-$target" \
  --build-property "compiler.cpp.extra_flags=$flags" -b "$fqbn" firmware/HexPortable
