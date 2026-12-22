#!/usr/bin/env bash
set -eu
cd "$(dirname "$0")"
# Tab5 uses Arduino-ESP32 3.3.7 with M5Unified and M5GFX at the revisions in README.md.
arduino-cli compile --jobs 8 --build-path "$PWD/build-tab" -b esp32:esp32:m5stack_tab5:ChipVariant=prev3,PSRAM=enabled firmware/HexDeck
python3 package.py
