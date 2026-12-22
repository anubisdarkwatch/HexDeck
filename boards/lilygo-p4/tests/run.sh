#!/bin/bash
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
for t in panel advertisement watch dualband arsenal screens; do
  [ -f "$t.cpp" ] || continue
  g++ -std=c++17 -O2 -fsanitize=address,undefined -fno-sanitize-recover -no-pie "$t.cpp" -o "$tmp/$t"
  ASAN_OPTIONS=detect_leaks=0 "$tmp/$t" "$@"
done
python3 storage.py
