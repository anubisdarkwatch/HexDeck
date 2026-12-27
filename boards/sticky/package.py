from pathlib import Path
import hashlib,re,struct,subprocess,os
base=Path(__file__).resolve().parent
esp=Path(os.environ.get('ARDUINO_DIRECTORIES_DATA',Path.home()/'.arduino15'))/'packages/esp32/tools/esptool_py/5.3.1/esptool'
version=re.search(r'"(.+)"',(base/'firmware/HexDeck/Version.h').read_text())[1]
out=base.parents[1]/'docs/firmware'
out.mkdir(parents=True,exist_ok=True)
d=Path(os.environ.get('HEX_BUILD',base))/'build-sticky'
sdk=(d/'sdkconfig').read_text().splitlines()
assert 'CONFIG_IDF_TARGET_ESP32S3=y' in sdk
# The board has octal PSRAM; Arduino selects it through the qio_opi library variant.
assert '/qio_opi/include' in (d/'compile_commands.json').read_text()
for src in (base/'firmware/HexDeck').glob('*'):
    if src.suffix in ['.cpp','.h']:
        assert (d/'sketch'/src.name).read_bytes().split(b'\n',1)[1]==src.read_bytes(),src
def part(ext):
    return (d/('HexDeck.ino'+ext+'.bin')).read_bytes()
full,boot,pt,app=map(part,['.merged','.bootloader','.partitions',''])
assert ('HEXDECK '+version).encode() in app and b'Hold OK to sleep' in app
for suffix in ('.bootloader',''):
    report=subprocess.check_output([esp,'image-info',d/('HexDeck.ino'+suffix+'.bin')],text=True)
    assert 'Detected image type: ESP32-S3' in report and report.count('(valid)')>=2 and 'Flash size: 16MB' in report,report
start,size=struct.unpack_from('<II',pt,pt.index(b'app0\0')-8)
assert start==65536 and len(app)<=size
# The S3 ROM loads the second-stage bootloader from 0x0, unlike the P4 (0x2000).
expected=bytearray(b'\xff'*len(full))
for off,data in [(0,boot),(32768,pt),(57344,(d/'boot_app0.bin').read_bytes()),(65536,app)]:
    expected[off:off+len(data)]=data
assert expected==full
data=full[:65536+len(app)]
fname='HexDeck-reTerminal-Sticky-v'+version+'.bin'
(out/fname).write_bytes(data)
(base/'SHA256SUMS.txt').write_text(hashlib.sha256(data).hexdigest()+'  ../../docs/firmware/'+fname+'\n')
print('Verified',fname,len(data))
