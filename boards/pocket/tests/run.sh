#!/usr/bin/env bash
# Host checks for the pocket HEXDECK: the real main.cpp with stand-in hardware.
# Give a directory to keep a picture of every screen.
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d); trap 'rm -rf "$tmp"' EXIT
cp ../firmware/HexDeck/*.h ../firmware/HexDeck/main.cpp "$tmp/"; cp host/Radio.h host/FieldCard.h host/AirLink.h "$tmp/"
g++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -Wall -Wno-unused-function -Wno-unused-variable -I"$tmp" -Ihost screens.cpp -o "$tmp/screens"
if [ $# -gt 0 ]; then mkdir -p "$1"; cd "$1"; "$tmp/screens" save; else "$tmp/screens"; fi
