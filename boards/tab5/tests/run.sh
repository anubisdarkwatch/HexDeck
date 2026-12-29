#!/bin/bash
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for t in advertisement watch dualband arsenal ward ota boot join; do
  g++ -std=c++17 -O2 -fsanitize=address,undefined -fno-sanitize-recover -no-pie "$t.cpp" -o "$tmp/$t"
  ASAN_OPTIONS=detect_leaks=0 "$tmp/$t" "$@"
done
python3 storage.py
