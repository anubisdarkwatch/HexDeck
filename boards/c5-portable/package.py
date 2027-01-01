"""Check a portable C5 build and write its merged USB-installer image.

    package.py devkit|xiao|tdongle

The T-Dongle's image holds the scanner too, so build c5-scanner for tdongle first.
"""
from pathlib import Path
import hashlib,os,struct,subprocess,sys
target=sys.argv[1]
# flash size, name of the board
flash,name={'xiao':('8MB','XIAO-ESP32C5'),'devkit':('4MB','ESP32-C5-4MB'),'tdongle':('16MB','T-Dongle-C5')}[target]
base=Path(__file__).resolve().parent
version=(base/'firmware/HexPortable/Version.h').read_text().split('"')[1]
core=Path(os.environ.get('ARDUINO_DIRECTORIES_DATA',Path.home()/'.arduino15'))/'packages/esp32'
esp=core/'tools/esptool_py/5.3.1/esptool'
builds=Path(os.environ.get('HEX_BUILD',base))
d=builds/('build-portable-'+target)
def fresh(build,sources):
    for src in sources.glob('*'):
        if src.suffix in ('.cpp','.h'):
            assert (build/'sketch'/src.name).read_bytes().split(b'\n',1)[1]==src.read_bytes(),src
def checked(file):
    report=subprocess.check_output([esp,'image-info',file],text=True)
    assert 'Detected image type: ESP32-C5\n' in report and report.count('(valid)')>=2 and f'Flash size: {flash}' in report,report
    return file.read_bytes()
fresh(d,base/'firmware/HexPortable')
part=lambda ext:d/('HexPortable.ino'+ext+'.bin')
boot,app=checked(part('.bootloader')),checked(part(''))
assert version.encode() in app
fname=f'HexDeck-Portable-{name}-v{version}.bin'
out=base.parents[1]/'docs/firmware'/fname
if target=='tdongle':
    scanner=Path(os.environ.get('HEX_BUILD',base.parent/'c5-scanner'))/'build-c5-tdongle'
    fresh(scanner,base.parent/'c5-scanner/firmware/HexScanC5')
    second=checked(scanner/'HexScanC5.ino.bin')
    gen=next((core/'hardware/esp32').glob('*/tools/gen_esp32part.py'))
    subprocess.run([sys.executable,base/'dongle_both.py',d,scanner,gen,out],check=True)
    data=out.read_bytes()
    assert data[0x2000:0x2000+len(boot)]==boot and data[0x10000:0x10000+len(app)]==app and data[0x310000:]==second
else:
    table=part('.partitions').read_bytes()
    start,size=struct.unpack_from('<II',table,table.index(b'app0\0')-8)
    assert start==0x10000 and len(app)<=size
    full=part('.merged').read_bytes()
    data=full[:0x10000+len(app)]
    for at,x in ((0x2000,boot),(0x8000,table),(0xE000,(d/'boot_app0.bin').read_bytes()),(0x10000,app)): assert data[at:at+len(x)]==x
    out.write_bytes(data)
sums=base/'SHA256SUMS.txt'
lines=[l for l in (sums.read_text().splitlines() if sums.exists() else []) if not l.endswith(fname)]
lines.append(hashlib.sha256(data).hexdigest()+'  ../../docs/firmware/'+fname)
sums.write_text('\n'.join(sorted(lines,key=lambda l:l.split()[1]))+'\n')
print('Verified',fname,len(data))
