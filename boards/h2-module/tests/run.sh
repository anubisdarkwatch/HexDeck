#!/bin/bash
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# The host link takes the shared headers from the module, so that each is there once.
cp ../../crowpanel-p4/firmware/HexDeck/DualBand.h "$tmp/"
g++ -std=c++17 -O1 -fsanitize=address,undefined -fno-sanitize-recover -no-pie -Istubs -I"$tmp" -I../firmware/HexRadioH2 link.cpp -o "$tmp/link"
ASAN_OPTIONS=detect_leaks=0 "$tmp/link"
