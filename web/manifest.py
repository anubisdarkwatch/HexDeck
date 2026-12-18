from pathlib import Path
import hashlib,json
base=Path(__file__).resolve().parents[1]/'docs'
# board key, filename marker, chip, ESP image chip ID, bootloader offset, version
boards=[('lily','T-Display-P4-AMOLED','ESP32-P4',18,0x2000,'1.3.1'),
        ('tab','Tab5','ESP32-P4',18,0x2000,'1.2.2'),
        ('s3','ESP32-8048S043','ESP32-S3',9,0x0,'1.3.0')]
data=[]
for f in sorted((base/'firmware').glob('*.bin')):
    board,_,chip,chip_id,boot,version=next(b for b in boards if '-'+b[1]+'-' in f.name)
    raw=f.read_bytes()
    # Bootloader and app image magic, and the app's target chip ID.
    assert raw[boot]==raw[0x10000]==0xE9 and raw[0x1000C]==chip_id,f.name
    if chip=='ESP32-P4':
        recent='v3.01-plus' in f.name
        lo,hi=(301,399) if recent else (1,199)
    else:
        lo,hi=0,99
    data.append(dict(board=board,chip=chip,chipId=chip_id,boot=boot,min=lo,max=hi,
                     version=version,file=f.name,size=len(raw),sha=hashlib.sha256(raw).hexdigest()))
assert len(data)==4 and {d['board'] for d in data}=={'lily','tab','s3'}
(base/'images.js').write_text("export const images = "+json.dumps(data,indent=2)+";\n")
