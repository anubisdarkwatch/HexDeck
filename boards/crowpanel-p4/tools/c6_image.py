#!/usr/bin/env python3
"""Pack Espressif's ESP-Hosted firmware for the C6 into C6Image.h.

Usage: c6_image.py esp32c6-v2.13.1.bin 2.13.1

The file comes from the gh-pages branch of espressif/arduino-esp32, folder
hosted/. Its version must be the one the Arduino core's host side uses
(ESP_HOSTED_VERSION_* in the esp32p4 libraries).
"""
from pathlib import Path
import hashlib, struct, sys, zlib

raw = Path(sys.argv[1]).read_bytes()
version = sys.argv[2]
assert raw[0] == 0xE9 and struct.unpack_from('<H', raw, 12)[0] == 13, 'not an ESP32-C6 image'
assert raw[48:80].rstrip(b'\0') == version.encode() and b'network_adapter' in raw[80:112], 'another version'
packed = zlib.compress(raw, 9)
digest = hashlib.sha256(raw).hexdigest()
lines = []
for i in range(0, len(packed), 40):
    lines.append(','.join(map(str, packed[i:i + 40])))
out = Path(__file__).resolve().parents[1] / 'firmware/HexDeck/C6Image.h'
out.write_text(f'''#pragma once
// ESP-Hosted {version} for the ESP32-C6, by Espressif (Apache-2.0), zlib-packed.
// Written by tools/c6_image.py. SHA-256 of the unpacked file:
// {digest}
#include <cstdint>
namespace c6 {{
constexpr uint32_t ImageVersion[3]={{{version.replace('.', ',')}}};
constexpr uint32_t ImageSize={len(raw)};
constexpr uint8_t ImageDigest[32]={{{','.join('0x' + digest[i:i + 2] for i in range(0, 64, 2))}}};
const uint8_t imagePacked[]={{
''' + ',\n'.join(lines) + '};\n}\n')
print(len(raw), '->', len(packed), 'header', out.stat().st_size)
