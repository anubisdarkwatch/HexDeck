"""Check that sources copied between board ports have not drifted apart.

Each board folder must stay buildable on its own in the Arduino IDE, so shared
files are copied rather than linked. Git stores identical copies once. This
check keeps them identical, and limits the near-identical files to the
board-specific lines listed below.
"""
from pathlib import Path
import difflib, re, sys

root = Path(__file__).resolve().parents[1] / 'boards'
boards = ['tab5', 'lilygo-p4', 'esp32-8048s043', 'crowpanel-p4', 'sticky']
fw = 'firmware/HexDeck/'
identical = {
    tuple(boards): [fw + n for n in ['Advertisement.h', 'ChannelMap.h', 'DarkwatchAssets.h',
                                     'FieldCard.h', 'FieldFormat.h', 'GlyphRain.h', 'HexDeck.ino',
                                     'Monitor.h', 'Results.h', 'ToolIcons.h', 'DualBand.h', 'Arsenal.h',
                                     'Live.h', 'Fx.h', 'Boot.h', 'Version.h', 'Ota.h', 'Updater.h', 'Pages.h', 'Tools.h',
                                     'Makers.h', 'Ward.h', 'Demo.h', 'LongRange.h', 'Join.h']]
                    + ['tests/advertisement.cpp', 'tests/watch.cpp', 'tests/storage.py', 'tests/dualband.cpp',
                       'tests/arsenal.cpp', 'tests/ward.cpp', 'tests/join.cpp', 'tests/ota.cpp', 'tests/boot.cpp'],
    ('tab5', 'crowpanel-p4'): [fw + 'AirLink.h', fw + 'Qr.h', fw + 'WebPage.h', fw + 'WebUi.h', fw + 'WebScreen.h'],
    ('lilygo-p4', 'esp32-8048s043', 'crowpanel-p4', 'sticky'): [fw + 'partitions.csv', fw + 'Keys.h', 'tests/run.sh'],
    # The CrowPanel and the Sticky have the same 800 x 480 panel format and touch chip as the Suntons.
    ('esp32-8048s043', 'crowpanel-p4', 'sticky'): [fw + 'S3Geometry.h', fw + 'Darkwatch.h', 'tests/panel.cpp'],
}
# Lines allowed to differ between the P4 and ESP32-S3 ports.
board_lines = [r'clock\(stamp', r'HEXDECK_VERSION', r'WiFi\.setPins', r'2\.4 GHz \+ BLE', r'HEXDECK_(TAG|LABEL)', r'C6 radio error|Radio error\. Tap Rescan',
               r'^// .*(T-Display-P4|ESP32-S3|CrowPanel).*(transport|radio)']
similar = {('lilygo-p4', 'esp32-8048s043'): [fw + 'main.cpp', fw + 'Radio.h', fw + 'Darkwatch.h'],
           ('crowpanel-p4', 'esp32-8048s043'): [fw + 'main.cpp', fw + 'Radio.h'],
           ('sticky', 'esp32-8048s043'): [fw + 'main.cpp', fw + 'Radio.h']}

errors = []
for group, files in identical.items():
    for name in files:
        data = {b: (root / b / name).read_bytes() for b in group}
        if len(set(data.values())) != 1:
            errors.append(f'{name} differs between ' + ', '.join(group))
for (a, b), files in similar.items():
    for name in files:
        left = (root / a / name).read_text().splitlines()
        right = (root / b / name).read_text().splitlines()
        for line in difflib.unified_diff(left, right, lineterm='', n=0):
            if line[:1] in '+-' and not line.startswith(('+++', '---')):
                text = line[1:].strip()
                if not any(re.search(p, text) for p in board_lines):
                    errors.append(f'{name}: unexpected {a}/{b} difference: {line}')
# The pocket board runs main.cpp as it is and draws it in its own way.
for name in ['main.cpp', 'Radio.h', 'partitions.csv', 'HexDeck.ino', 'Advertisement.h', 'FieldCard.h', 'FieldFormat.h', 'Monitor.h', 'DualBand.h', 'Arsenal.h', 'Live.h',
             'Fx.h', 'Boot.h', 'Version.h', 'Ota.h', 'Updater.h', 'Pages.h', 'Tools.h', 'Makers.h', 'Ward.h', 'Demo.h', 'LongRange.h', 'Keys.h']:
    if (root / 'pocket' / fw / name).read_bytes() != (root / 'esp32-8048s043' / fw / name).read_bytes():
        errors.append(f'pocket/{name} differs from esp32-8048s043')
# HEXDECK Lite keeps main.cpp's logic and replaces only label(), which fits and
# word-wraps text for 320 x 240 panels.
lite = root / 'lite/firmware/HexDeckLite/'
for name in ['Advertisement.h', 'FieldCard.h', 'FieldFormat.h', 'Monitor.h', 'DualBand.h', 'Arsenal.h', 'Live.h', 'Fx.h', 'Boot.h', 'Version.h', 'Ota.h', 'Updater.h',
             'Pages.h', 'Tools.h', 'Makers.h', 'Ward.h', 'Demo.h', 'LongRange.h', 'Keys.h']:
    if (lite / name).read_bytes() != (root / 'esp32-8048s043' / fw / name).read_bytes():
        errors.append(f'lite/{name} differs from esp32-8048s043')
for name in ['Arsenal.h', 'Live.h', 'LongRange.h']:
    if (root / 'c5-scanner/firmware/HexScanC5' / name).read_bytes() != (root / 'esp32-8048s043' / fw / name).read_bytes():
        errors.append(f'c5-scanner/{name} differs from esp32-8048s043')
for name in ['Arsenal.h', 'Live.h', 'LongRange.h', 'Version.h']:
    if (root / 'h2-module/firmware/HexRadioH2' / name).read_bytes() != (root / 'esp32-8048s043' / fw / name).read_bytes():
        errors.append(f'h2-module/{name} differs from esp32-8048s043')
for name in ['DualBand.h', 'Live.h', 'Arsenal.h', 'Version.h']:
    if (root / 'c5-portable/firmware/HexPortable' / name).read_bytes() != (root / 'esp32-8048s043' / fw / name).read_bytes():
        errors.append(f'c5-portable/{name} differs from esp32-8048s043')
for name, home in [('Screen.h', 'c5-scanner/firmware/HexScanC5'), ('Scan.h', 'c5-scanner/firmware/HexScanC5'), ('C5Assets.h', 'c5-scanner/firmware/HexScanC5'), ('Qr.h', 'crowpanel-p4/' + str(fw))]:
    if (root / 'c5-portable/firmware/HexPortable' / name).read_bytes() != (root / home / name).read_bytes():
        errors.append(f'c5-portable/{name} differs from {home}')
if (root / 'c5-portable/firmware/HexPortable/AirLink.h').read_bytes() != (root / 'crowpanel-p4' / fw / 'AirLink.h').read_bytes():
    errors.append('c5-portable/AirLink.h differs from crowpanel-p4')
if (root / 'pocket' / fw / 'AirLink.h').read_bytes() != (root / 'crowpanel-p4' / fw / 'AirLink.h').read_bytes():
    errors.append('pocket/AirLink.h differs from crowpanel-p4')
if (root / 'h2-module/firmware/HexRadioH2/Mesh154.h').read_bytes() != (root / 'c5-scanner/firmware/HexScanC5/Mesh154.h').read_bytes():
    errors.append('h2-module/Mesh154.h differs from c5-scanner')
def without_label(path):
    text = path.read_text()
    start = text.index('void label(int x,int y,const char *value,int size=2) {')
    end = text.index('\n}\n', start) + 3
    return (text[:start] + text[end:]).splitlines()
for line in difflib.unified_diff(without_label(root / 'esp32-8048s043' / fw / 'main.cpp'),
                                 without_label(lite / 'main.cpp'), lineterm='', n=0):
    if line[:1] in '+-' and not line.startswith(('+++', '---')) and not re.search(r'clock\(stamp', line):
        errors.append(f'lite/main.cpp: unexpected difference from esp32-8048s043: {line}')
if errors:
    print('\n'.join(errors))
    sys.exit(1)
print('Shared board sources are in sync.')
