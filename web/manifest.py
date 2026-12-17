from pathlib import Path
import hashlib,json
base=Path(__file__).resolve().parents[1]/'docs'
data=[]
for f in sorted((base/'firmware').glob('*.bin')):
    lily='AMOLED' in f.name
    recent='v3.01-plus' in f.name
    raw=f.read_bytes()
    assert raw[8192]==raw[65536]==233 and raw[65548]==18
    data.append(dict(board='lily' if lily else 'tab',min=301 if recent else 1,max=399 if recent else 199,
                     version='1.3.0' if lily else '1.2.1',file=f.name,size=len(raw),sha=hashlib.sha256(raw).hexdigest()))
assert len(data)==3
(base/'images.js').write_text("export const images = "+json.dumps(data,indent=2)+";\n")
