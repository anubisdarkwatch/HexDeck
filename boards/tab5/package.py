from pathlib import Path
import hashlib,re,struct,subprocess,os
base=Path(__file__).resolve().parent
version=re.search(r'"(.+)"',(base/'firmware/HexDeck/Version.h').read_text())[1]
esp=Path(os.environ.get('ARDUINO_DIRECTORIES_DATA',Path.home()/'.arduino15'))/'packages/esp32/tools/esptool_py/5.1.0/esptool'
out=base.parents[1]/'docs/firmware'
d=Path(os.environ.get('HEX_BUILD',base))/'build-tab'
for src in (base/'firmware/HexDeck').glob('*'):
    if src.suffix in ['.cpp','.h']:
        assert (d/'sketch'/src.name).read_bytes().split(b'\n',1)[1]==src.read_bytes(),src
def part(ext):
    return (d/('HexDeck.ino'+ext+'.bin')).read_bytes()
full,boot,pt,app=map(part,['.merged','.bootloader','.partitions',''])
assert ('HEXDECK '+version).encode() in app
for suffix in ('.bootloader',''):
    report=subprocess.check_output([esp,'image-info',d/('HexDeck.ino'+suffix+'.bin')],text=True)
    assert 'Detected image type: ESP32-P4' in report and report.count('(valid)')>=2,report
start,size=struct.unpack_from('<II',pt,pt.index(b'app0\0')-8)
assert start==65536 and len(app)<=size
# Core 3.3.7 does not copy boot_app0.bin into the build; the boot-region
# digest below covers the OTA selector instead.
for off,data in [(8192,boot),(32768,pt),(65536,app)]:
    assert full[off:off+len(data)]==data,off
assert full[65536+len(app):].strip(b'\xff')==b''
# The app-only upgrade keeps the settings area, so the boot region must match
# the earlier merged releases byte for byte.
prior=base/'upgrade/boot-region.sha256'
head=full[:65536]
assert hashlib.sha256(head).hexdigest()==prior.read_text().split()[0],'Bootloader or partitions changed; app-only upgrade is unsafe'
merged='HexDeck-Tab5-preV3-Darkwatch-v'+version+'.bin'
upgrade='upgrade/HexDeck-Tab5-preV3-v'+version+'-app-only.bin'
(out/merged).write_bytes(head+app)
(base/upgrade).write_bytes(app)
(base/'SHA256SUMS.txt').write_text(hashlib.sha256(head+app).hexdigest()+'  ../../docs/firmware/'+merged+'\n'
                                  +hashlib.sha256(app).hexdigest()+'  '+upgrade+'\n')
print('Verified',merged,len(head)+len(app),'and',upgrade,len(app))
