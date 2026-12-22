#!/usr/bin/env bash
# Host checks for HEXDECK Lite: draws every main screen with the real drawing
# kit and main.cpp's label(), failing if anything lands off the 320 x 240 panel.
set -eu
cd "$(dirname "$0")"
out=${1:-$(mktemp -d)}
mkdir -p "$out"
sed -n '/^void label(int x,int y,const char \*value,int size=2) {$/,/^}$/p' ../firmware/HexDeckLite/main.cpp > "$out/label.inc"
grep -q 'darkwatch::text' "$out/label.inc"
g++ -std=c++17 -O1 -Wall -Wno-unused-function -I../firmware/HexDeckLite -I"$out" preview.cpp -o "$out/preview"
(cd "$out" && ./preview)
