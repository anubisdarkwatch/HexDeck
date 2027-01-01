#!/usr/bin/env bash
# The shared firmware sources with this app's stand-ins on top, in directory $1.
set -eu
cd "$(dirname "$0")"
mkdir -p "$1"
cp ../../esp32-8048s043/firmware/HexDeck/*.h ../../esp32-8048s043/firmware/HexDeck/main.cpp "$1/"
rm -f "$1/S3Geometry.h"
cp Radio.h AirLink.h FieldCard.h S3Board.h Mirror.h "$1/"
