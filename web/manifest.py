from pathlib import Path
import hashlib,json,re
root=Path(__file__).resolve().parents[1]
base=root/'docs'
host=re.search(r'"(.+)"',(root/'boards/esp32-8048s043/firmware/HexDeck/Version.h').read_text())[1]
# board key, filename marker, chip, ESP image chip ID, bootloader offset, version
boards=[('lily','T-Display-P4-AMOLED','ESP32-P4',18,0x2000,host),
        ('crow','CrowPanel-5-P4','ESP32-P4',18,0x2000,host),
        ('tab','Tab5','ESP32-P4',18,0x2000,host),
        ('sticky','reTerminal-Sticky','ESP32-S3',9,0x0,host),
        ('pocket','Pocket-XIAO-1.47','ESP32-S3',9,0x0,host),
        ('s3','ESP32-8048S043','ESP32-S3',9,0x0,host),
        ('s5','ESP32-8048S050','ESP32-S3',9,0x0,host),
        ('s7','ESP32-8048S070','ESP32-S3',9,0x0,host),
        ('cyd','Lite-CYD-ESP32-2432S028R','ESP32',0,0x1000,host),
        ('cyd32','Lite-CYD-ESP32-2432S032C','ESP32',0,0x1000,host),
        ('core2','Lite-M5Stack-Core2','ESP32',0,0x1000,host),
        ('cores3','Lite-M5Stack-CoreS3','ESP32-S3',9,0x0,host),
        # HEXDECK C5 dual-band scanners
        ('c5xiao','C5-Scanner-XIAO-ESP32C5','ESP32-C5',23,0x2000,'2.12.0'),
        ('c5devkit','C5-Scanner-ESP32-C5-DevKitC-1','ESP32-C5',23,0x2000,'2.12.0'),
        ('c5dongle','C5-Scanner-LilyGO-T-Dongle-C5','ESP32-C5',23,0x2000,'2.12.0'),
        # Portable C5: the browser is the screen. The T-Dongle's image holds the scanner too.
        ('p5dongle','Portable-T-Dongle-C5','ESP32-C5',23,0x2000,host),
        ('p5xiao','Portable-XIAO-ESP32C5','ESP32-C5',23,0x2000,host),
        ('p5devkit','Portable-ESP32-C5-4MB','ESP32-C5',23,0x2000,host),
        # HEXDECK radio module for a CrowPanel
        ('h2','H2-Module-ESP32-H2','ESP32-H2',16,0x0,host)]
data=[]
for f in sorted((base/'firmware').glob('*.bin')):
    board,_,chip,chip_id,boot,version=next(b for b in boards if '-'+b[1]+'-' in f.name)
    assert f.name.endswith('-v'+version+'.bin'),f.name
    raw=f.read_bytes()
    # Bootloader and app image magic, and the app's target chip ID.
    assert raw[boot]==raw[0x10000]==0xE9 and raw[0x1000C]==chip_id,f.name
    if chip=='ESP32-P4':
        recent='-v3.01-plus-' in f.name or '-V2.0-' in f.name
        lo,hi=(301,399) if recent else (1,199)
    else:
        # esptool-js reports ESP32 revisions as 0-3, S3, C5 and H2 as major*100+minor.
        lo,hi=(0,199) if chip in ('ESP32-C5','ESP32-H2') else (0,99)
    # Flash size from the bootloader header, in MB (the installer checks it).
    flash=1<<(raw[boot+3]>>4)
    data.append(dict(board=board,chip=chip,chipId=chip_id,boot=boot,min=lo,max=hi,
                     flash=flash,version=version,file=f.name,size=len(raw),sha=hashlib.sha256(raw).hexdigest()))
assert len(data)==21 and {d['board'] for d in data}=={b[0] for b in boards}
(base/'images.js').write_text("export const images = "+json.dumps(data,indent=2)+";\n")
# The list boards read over Wi-Fi: the app part of each merged file, which starts
# at 64 KB. The CYDs have one app slot and the add-ons no network, so no entry.
lines=['hexdeck-ota 1']
for d in data:
    if d['board'] in ('cyd','cyd32') or d['board'].startswith(('c5','p5')) or d['board']=='h2': continue
    app=(base/'firmware'/d['file']).read_bytes()[0x10000:]
    key=d['board']+({1:'-prev3',301:'-v3'}[d['min']] if d['board'] in ('lily','crow') else '')
    lines.append(f"{key} {d['version']} {len(app)} {hashlib.sha256(app).hexdigest()} {d['file']}")
assert len(lines)==13
(base/'ota.txt').write_text('\n'.join(lines)+'\n')
