#!/bin/bash
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
# screens.cpp draws text with main.cpp's own label().
sed -n '/^void label(int x,int y,const char \*value,int size=2) {$/,/^}$/p' ../firmware/HexDeck/main.cpp > "$tmp/label.inc"
# The survey list of the e-paper boards.
sed -n '/^constexpr int Rows = 4,.*RowWide = 800;/p' ../firmware/HexDeck/main.cpp > "$tmp/rows.inc"
sed -n '/^inline void printAt(/,/^}$/p' ../firmware/HexDeck/ColorBoard.h > "$tmp/print.inc"
trap 'rm -rf "$tmp"' EXIT
for t in panel ink advertisement watch dualband arsenal ward ota boot screens air pairing waves video join web; do
  [ -f "$t.cpp" ] || continue
  g++ -std=c++17 -O2 -fsanitize=address,undefined -fno-sanitize-recover -no-pie -I"$tmp" -I../firmware/HexDeck -Inimble "$t.cpp" -o "$tmp/$t"
  ASAN_OPTIONS=detect_leaks=0 "$tmp/$t" "$@"
done
python3 storage.py
if [ -f c6_image.py ]; then python3 c6_image.py; fi
