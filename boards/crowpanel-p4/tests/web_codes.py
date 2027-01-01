"""Reads back the QR codes that web.cpp wrote. Usage: web_codes.py <directory>
Needs OpenCV and zbar (pip install opencv-python-headless pyzbar; apt install libzbar0)."""
import sys, cv2, numpy as np
from pyzbar import pyzbar
folder = sys.argv[1]
lines = open(folder + '/codes.txt').read().split('\n')
read = lambda img: [r.data.decode() for r in pyzbar.decode(img, symbols=[pyzbar.ZBarSymbol.QRCODE])]
n = 0
for i in range(0, len(lines) - 1, 30):
    dark = np.array([[c == '#' for c in row] for row in lines[i + 1:i + 30]])
    img = np.where(np.pad(dark, 4), 0, 235).astype(np.uint8).repeat(6, 0).repeat(6, 1)
    assert read(img) == [lines[i]], lines[i]
    n += 1
# On the screens, at the panel's 800 x 480.
for name, want in [('web-own', {'WIFI:T:WPA', 'http://192'}), ('web-joined', {'http://192'})]:
    img = cv2.resize(cv2.imread(f'{folder}/{name}.ppm'), (800, 480), interpolation=cv2.INTER_AREA)
    got = read(cv2.cvtColor(img, cv2.COLOR_BGR2GRAY))
    assert {g[:10] for g in got} == want, got
    print(name, got)
print(n, 'codes read back')
