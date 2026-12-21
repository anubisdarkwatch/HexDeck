from pathlib import Path
import hashlib,json
base=Path(__file__).resolve().parents[1]/'docs'
# board key, filename marker, chip, ESP image chip ID, bootloader offset, version
boards=[('lily','T-Display-P4-AMOLED','ESP32-P4',18,0x2000,'1.3.1'),
        ('tab','Tab5','ESP32-P4',18,0x2000,'1.3.0'),
        ('s3','ESP32-8048S043','ESP32-S3',9,0x0,'1.4.0'),
        ('s5','ESP32-8048S050','ESP32-S3',9,0x0,'1.4.0'),
        ('s7','ESP32-8048S070','ESP32-S3',9,0x0,'1.4.0'),
        ('cyd','Lite-CYD-ESP32-2432S028R','ESP32',0,0x1000,'1.1.0'),
        ('cyd32','Lite-CYD-ESP32-2432S032C','ESP32',0,0x1000,'1.1.0'),
        ('core2','Lite-M5Stack-Core2','ESP32',0,0x1000,'1.1.0'),
        ('cores3','Lite-M5Stack-CoreS3','ESP32-S3',9,0x0,'1.1.0'),
        # HEXDECK C5 dual-band scanners
        ('c5xiao','C5-Scanner-XIAO-ESP32C5','ESP32-C5',23,0x2000,'1.0.0'),
        ('c5devkit','C5-Scanner-ESP32-C5-DevKitC-1','ESP32-C5',23,0x2000,'1.0.0'),
        ('c5dongle','C5-Scanner-LilyGO-T-Dongle-C5','ESP32-C5',23,0x2000,'1.0.0')]
data=[]
for f in sorted((base/'firmware').glob('*.bin')):
    board,_,chip,chip_id,boot,version=next(b for b in boards if '-'+b[1]+'-' in f.name)
    assert f.name.endswith('-v'+version+'.bin'),f.name
    raw=f.read_bytes()
    # Bootloader and app image magic, and the app's target chip ID.
    assert raw[boot]==raw[0x10000]==0xE9 and raw[0x1000C]==chip_id,f.name
    if chip=='ESP32-P4':
        recent='v3.01-plus' in f.name
        lo,hi=(301,399) if recent else (1,199)
    else:
        # esptool-js reports ESP32 revisions as 0-3, S3 and C5 as major*100+minor.
        lo,hi=(0,199) if chip=='ESP32-C5' else (0,99)
    # Flash size from the bootloader header, in MB (the installer checks it).
    flash=1<<(raw[boot+3]>>4)
    data.append(dict(board=board,chip=chip,chipId=chip_id,boot=boot,min=lo,max=hi,
                     flash=flash,version=version,file=f.name,size=len(raw),sha=hashlib.sha256(raw).hexdigest()))
assert len(data)==13 and {d['board'] for d in data}=={b[0] for b in boards}
(base/'images.js').write_text("export const images = "+json.dumps(data,indent=2)+";\n")
