"""Puts the portable C5 and the C5 scanner into one image for the T-Dongle-C5.

    dongle_both.py PORTABLE_BUILD SCANNER_BUILD GEN_ESP32PART OUT

The builds are the folders that build.sh makes for tdongle; GEN_ESP32PART is
tools/gen_esp32part.py of the Arduino core. The portable starts first. BOOT,
pressed during the start animation, changes to the other one: see Screen.h.
"""
import pathlib, subprocess, sys

portable, scanner, gen, out = map(pathlib.Path, sys.argv[1:])
table = out.with_suffix('.partitions')
subprocess.run([sys.executable, gen, '-q', '--flash-size', '16MB', pathlib.Path(__file__).with_name('dongle_both.csv'), table], check=True)
parts = {0x2000: (portable / 'HexPortable.ino.bootloader.bin').read_bytes(), 0x8000: table.read_bytes(),
         0xe000: (portable / 'boot_app0.bin').read_bytes(),
         0x10000: (portable / 'HexPortable.ino.bin').read_bytes(), 0x310000: (scanner / 'HexScanC5.ino.bin').read_bytes()}
table.unlink()
image = bytearray()
for at, data in sorted(parts.items()):
    assert len(image) <= at, hex(at)
    image += b'\xff' * (at - len(image)) + data
assert len(image) <= 0x610000 and all(len(parts[a]) <= 0x300000 for a in (0x10000, 0x310000))
assert b'T-Dongle-C5' in parts[0x310000] and b'HEXDONGLE-' in parts[0x10000]
out.write_bytes(image)
print(out.name, len(image))
