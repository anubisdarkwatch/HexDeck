"""Check a HEXDECK Lite build and write its merged USB-installer image."""
from pathlib import Path
import hashlib,re,struct,subprocess,os,sys
target=sys.argv[1]
# chip name for esptool, ESP image chip ID, bootloader offset, flash size, file name
targets={'cyd':('ESP32',0,0x1000,'4MB','HexDeck-Lite-CYD-ESP32-2432S028R'),
         'cyd32':('ESP32',0,0x1000,'4MB','HexDeck-Lite-CYD-ESP32-2432S032C'),
         'core2':('ESP32',0,0x1000,'16MB','HexDeck-Lite-M5Stack-Core2'),
         'cores3':('ESP32-S3',9,0x0,'16MB','HexDeck-Lite-M5Stack-CoreS3')}
chip,chip_id,boot_at,flash,name=targets[target]
base=Path(__file__).resolve().parent
version=re.search(r'"(.+)"',(base/'firmware/HexDeckLite/Version.h').read_text())[1]
esp=Path(os.environ.get('ARDUINO_DIRECTORIES_DATA',Path.home()/'.arduino15'))/'packages/esp32/tools/esptool_py/5.3.1/esptool'
out=base.parents[1]/'docs/firmware'
d=Path(os.environ.get('HEX_BUILD',base))/('build-lite-'+target)
for src in (base/'firmware/HexDeckLite').glob('*'):
    if src.suffix in ['.cpp','.h']:
        assert (d/'sketch'/src.name).read_bytes().split(b'\n',1)[1]==src.read_bytes(),src
def part(ext):
    return (d/('HexDeckLite.ino'+ext+'.bin')).read_bytes()
full,boot,pt,app=map(part,['.merged','.bootloader','.partitions',''])
label={'cyd':'CYD 2.8"','cyd32':'CYD 3.2"','core2':'M5Stack Core2','cores3':'M5Stack CoreS3'}[target]
assert ('HEXDECK Lite '+version+'  /  '+label).encode() in app
assert app[12]==chip_id and boot[0]==0xE9
for suffix in ('.bootloader',''):
    report=subprocess.check_output([esp,'image-info',d/('HexDeckLite.ino'+suffix+'.bin')],text=True)
    assert f'Detected image type: {chip}\n' in report and report.count('(valid)')>=2 and f'Flash size: {flash}' in report,report
start,size=struct.unpack_from('<II',pt,pt.index(b'app0\0')-8)
assert start==65536 and len(app)<=size
# Over-the-air updates need a second app slot. The 4 MB CYDs have no room for one.
assert (b'app1\0' in pt)==(flash=='16MB')
expected=bytearray(b'\xff'*len(full))
for off,data in [(boot_at,boot),(32768,pt),(57344,(d/'boot_app0.bin').read_bytes()),(65536,app)]:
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
