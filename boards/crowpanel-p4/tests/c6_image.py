"""C6Image.h unpacks to the ESP32-C6 firmware it names."""
from pathlib import Path
import hashlib, re, struct, zlib
text = (Path(__file__).resolve().parents[1] / 'firmware/HexDeck/C6Image.h').read_text()
raw = zlib.decompress(bytes(map(int, re.search(r'imagePacked\[\]=\{([\d,\s]+)\}', text)[1].replace('\n', '').split(','))))
version = re.search(r'ImageVersion\[3\]=\{([\d,]+)\}', text)[1].replace(',', '.')
digest = bytes(int(v, 16) for v in re.search(r'ImageDigest\[32\]=\{([^}]+)\}', text)[1].split(','))
assert len(raw) == int(re.search(r'ImageSize=(\d+)', text)[1]) and hashlib.sha256(raw).digest() == digest
assert raw[0] == 0xE9 and struct.unpack_from('<H', raw, 12)[0] == 13 and raw[48:80].rstrip(b'\0') == version.encode()
assert hashlib.sha256(raw[:-32]).digest() == raw[-32:]
print('C6 image checks passed.')
