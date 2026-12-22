#!/usr/bin/env bash
# Usage: ./build.sh cyd|cyd32|core2|cores3
set -eu
cd "$(dirname "$0")"
target=${1:?cyd, cyd32, core2 or cores3}
flags=
case $target in
  cyd)    fqbn="esp32:esp32:esp32:PartitionScheme=huge_app,FlashSize=4M" ;;
  cyd32)  fqbn="esp32:esp32:esp32:PartitionScheme=huge_app,FlashSize=4M"; flags=-DHEXDECK_CYD_32 ;;
  core2)  fqbn="esp32:esp32:m5stack_core2:PartitionScheme=default,PSRAM=disabled" ;;
  cores3) fqbn="esp32:esp32:m5stack_cores3:PartitionScheme=app3M_fat9M_16MB,PSRAM=enabled" ;;
  *) echo "unknown target $target" >&2; exit 1 ;;
esac
arduino-cli compile --jobs 8 --build-path "${HEX_BUILD:-$PWD}/build-lite-$target" \
  --build-property "compiler.cpp.extra_flags=$flags" -b "$fqbn" firmware/HexDeckLite
python3 package.py "$target"
