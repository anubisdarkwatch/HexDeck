"""Check a HEXDECK H2 radio module build and write its merged USB-installer image."""
from pathlib import Path
import hashlib,re,struct,subprocess,os
flash,name='4MB','HexDeck-H2-Module-ESP32-H2'
base=Path(__file__).resolve().parent
esp=Path(os.environ.get('ARDUINO_DIRECTORIES_DATA',Path.home()/'.arduino15'))/'packages/esp32/tools/esptool_py/5.3.1/esptool'
version=re.search(r'"(.+)"',(base/'firmware/HexRadioH2/Version.h').read_text())[1]
out=base.parents[1]/'docs/firmware'
d=Path(os.environ.get('HEX_BUILD',base))/'build-h2'
for src in (base/'firmware/HexRadioH2').glob('*'):
    if src.suffix in ['.cpp','.h']:
        assert (d/'sketch'/src.name).read_bytes().split(b'\n',1)[1]==src.read_bytes(),src
def part(ext):
    return (d/('HexRadioH2.ino'+ext+'.bin')).read_bytes()
full,boot,pt,app=map(part,['.merged','.bootloader','.partitions',''])
assert b'HXS1 RADIO ' in app and b' zigbee' in app and version.encode() in app
assert app[12]==16 and boot[12]==16 and boot[0]==0xE9      # ESP32-H2 image chip ID
for suffix in ('.bootloader',''):
    report=subprocess.check_output([esp,'image-info',d/('HexRadioH2.ino'+suffix+'.bin')],text=True)
    assert 'Detected image type: ESP32-H2\n' in report and report.count('(valid)')>=2 and f'Flash size: {flash}' in report,report
start,size=struct.unpack_from('<II',pt,pt.index(b'app0\0')-8)
assert start==65536 and len(app)<=size
expected=bytearray(b'\xff'*len(full))
for off,data in [(0,boot),(0x8000,pt),(0xE000,(d/'boot_app0.bin').read_bytes()),(0x10000,app)]:
    expected[off:off+len(data)]=data
assert expected==full
data=full[:65536+len(app)]
fname=f'{name}-v{version}.bin'
(out/fname).write_bytes(data)
sums=base/'SHA256SUMS.txt'
lines=[l for l in (sums.read_text().splitlines() if sums.exists() else []) if not l.endswith(fname)]
lines.append(hashlib.sha256(data).hexdigest()+'  ../../docs/firmware/'+fname)
sums.write_text('\n'.join(sorted(lines,key=lambda l:l.split()[1]))+'\n')
print('Verified',fname,len(data))
