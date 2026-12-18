#!/usr/bin/env bash
# Usage: ./build.sh cyd|core2|cores3
set -eu
cd "$(dirname "$0")"
target=${1:?cyd, core2 or cores3}
case $target in
  cyd)    fqbn="esp32:esp32:esp32:PartitionScheme=huge_app,FlashSize=4M" ;;
  core2)  fqbn="esp32:esp32:m5stack_core2:PartitionScheme=huge_app,PSRAM=disabled" ;;
  cores3) fqbn="esp32:esp32:m5stack_cores3:PartitionScheme=huge_app,PSRAM=enabled" ;;
  *) echo "unknown target $target" >&2; exit 1 ;;
esac
arduino-cli compile --jobs 8 --build-path "${HEX_BUILD:-$PWD}/build-lite-$target" -b "$fqbn" firmware/HexDeckLite
python3 package.py "$target"
