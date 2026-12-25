#!/bin/bash
set -eu
cd "$(dirname "$0")"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
g++ -std=c++17 -O1 -fsanitize=address,undefined -fno-sanitize-recover -no-pie -Istubs link.cpp -o "$tmp/link"
ASAN_OPTIONS=detect_leaks=0 "$tmp/link"
