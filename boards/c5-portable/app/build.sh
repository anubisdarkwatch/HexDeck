#!/usr/bin/env bash
# Builds the browser app and packs it into ../firmware/HexPortable/App.h, which is
# kept in Git so that the firmware needs no Emscripten. A directory as argument
# keeps the plain files too.
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
./gather.sh "$tmp/src"
mkdir "$tmp/out"
emcc -std=c++17 -O2 -fno-exceptions -fno-rtti -I"$tmp/src" -Ihost -DCONFIG_IDF_TARGET_ESP32S3=1 app.cpp -o "$tmp/out/app.js" \
  -s ASYNCIFY=1 -s ASYNCIFY_STACK_SIZE=65536 -s INITIAL_MEMORY=33554432 -s TOTAL_STACK=1048576 -s ENVIRONMENT=web -s FILESYSTEM=0 -s MALLOC=emmalloc \
  -s EXPORTED_FUNCTIONS='["_main","_malloc","_free"]' -s EXPORTED_RUNTIME_METHODS='["HEAPU8"]'
cp page.html "$tmp/out/index.html"; cp setup.html "$tmp/out/setup.html"
python3 pack.py "$tmp/out" ../firmware/HexPortable/App.h
if [ $# -gt 0 ]; then mkdir -p "$1"; cp "$tmp/out/"* "$1"; fi
