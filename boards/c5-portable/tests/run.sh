#!/usr/bin/env bash
# Tests without hardware. phone.cpp draws the T-Dongle's screen. frames.cpp checks what the C5 and the app say to each
# other. browser.js runs the built app in Chromium against a made-up C5; it needs
# Emscripten and Playwright and is skipped without them.
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
../app/gather.sh "$tmp/src"
cp ../firmware/HexPortable/Frames.h "$tmp/src/"
g++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover -no-pie -DCONFIG_IDF_TARGET_ESP32S3=1 -I"$tmp/src" -I../app/host frames.cpp -o "$tmp/frames"
ASAN_OPTIONS=detect_leaks=0 "$tmp/frames"
g++ -std=c++17 -fsyntax-only -DCONFIG_IDF_TARGET_ESP32S3=1 -I"$tmp/src" -I../app/host ../app/app.cpp && echo "app compiles"
mkdir "$tmp/dongle"
g++ -std=c++17 -O1 -g -Wall -fsanitize=address,undefined -fno-sanitize-recover -no-pie -DHEXPORTABLE_TDONGLE -I../../c5-scanner/tools/preview -I../firmware/HexPortable phone.cpp -o "$tmp/phone"
"$tmp/phone" "$tmp/dongle"
if command -v emcc >/dev/null && node -e "require('playwright')" 2>/dev/null; then
  cp ../firmware/HexPortable/App.h "$tmp/before.h"
  ../app/build.sh "$tmp/app" >/dev/null 2>&1
  cmp "$tmp/before.h" ../firmware/HexPortable/App.h || { echo "App.h was not up to date. It is now."; exit 1; }
  node setup.js "$@"
  node browser.js "$tmp/app" "$@"
  "$tmp/phone" "$tmp/dongle" "$tmp/app/shown.txt"
else echo "browser test skipped"; fi
if [ $# -gt 0 ]; then cp "$tmp"/dongle/*.ppm "$1"; fi
