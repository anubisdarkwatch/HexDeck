#pragma once
// The page of the Web UI: it shows pictures of the HEXDECK's own screen, one
// after another, and sends taps back.
namespace webui {
constexpr char Page[]=R"html(<!doctype html><html lang="en"><head><meta charset="utf-8"><title>HEXDECK</title>
<meta name="viewport" content="width=device-width,initial-scale=1,viewport-fit=cover,user-scalable=no">
<meta name="mobile-web-app-capable" content="yes"><meta name="theme-color" content="#000000"><link rel="icon" href="data:,">
<style>
html,body{margin:0;height:100%;background:#000;color:#e9d9a8;font:15px/1.5 ui-monospace,Menlo,Consolas,monospace;overflow:hidden;touch-action:none;-webkit-user-select:none;user-select:none}
#deck{position:fixed;inset:0;display:flex;flex-direction:column;align-items:center;justify-content:center;gap:14px}
#glass{position:relative;width:min(100vw,177.78vh);width:min(100dvw,177.78dvh);aspect-ratio:16/9;overflow:hidden}
canvas{display:block;width:100%;height:100%;cursor:pointer;-webkit-tap-highlight-color:transparent}
#mark{position:absolute;width:44px;height:44px;margin:-22px;border:2px solid #f0c75e;border-radius:50%;opacity:0;pointer-events:none}
#mark.on{animation:tap .45s ease-out}
@keyframes tap{from{opacity:1;transform:scale(.4)}to{opacity:0;transform:scale(1.2)}}
#hint{display:none;padding:0 24px;text-align:center;color:#a98a3f}
@media (orientation:portrait){#hint{display:block}}
#note{position:fixed;left:50%;bottom:max(14px,env(safe-area-inset-bottom));transform:translateX(-50%);padding:8px 18px;background:#160404;border:1px solid #c9a24a;color:#f3e3b0;text-align:center}
#note[hidden]{display:none}
</style></head><body>
<div id="deck"><div id="glass"><canvas id="screen" width="1280" height="720" aria-label="HEXDECK screen"></canvas><div id="mark"></div></div><div id="hint">Turn the phone sideways for a bigger screen.</div></div>
<div id="note" role="status">Waiting for the first picture...</div>
<script>
history.replaceState(null,'','/');
const canvas=document.getElementById('screen'),ctx=canvas.getContext('2d',{alpha:false}),note=document.getElementById('note'),mark=document.getElementById('mark');
let last=Date.now(),off=false;
const say=t=>{note.textContent=t||'';note.hidden=!t},rest=ms=>new Promise(r=>setTimeout(r,ms));
async function get(){
 const stop=new AbortController(),t=setTimeout(()=>stop.abort(),6000);
 try{const r=await fetch('/frame',{signal:stop.signal,cache:'no-store'});
  if(r.status===403){off=true;say('This link has ended. Scan the code on the HEXDECK screen again.');return}
  if(!r.ok)throw 0;
  const turn=+r.headers.get('X-Turn'),pic=await createImageBitmap(await r.blob());
  ctx.save();
  if(turn===1){ctx.translate(0,720);ctx.rotate(-Math.PI/2);ctx.drawImage(pic,0,0,720,1280)}
  else if(turn===3){ctx.translate(1280,0);ctx.rotate(Math.PI/2);ctx.drawImage(pic,0,0,720,1280)}
  else ctx.drawImage(pic,0,0,1280,720);
  ctx.restore();pic.close();last=Date.now();say('')}
 finally{clearTimeout(t)}
}
(async()=>{for(;!off;){if(document.hidden){await rest(300);last=Date.now();continue}
 const began=Date.now();try{await get()}catch(e){await rest(500)}
 await rest(Math.max(15,90-(Date.now()-began)))}})();
setInterval(()=>{if(off)return;const w=Date.now()-last;if(w>15000)say('No answer. Is the Web UI still on, and this device on the same Wi-Fi?');else if(w>1800)say('Hold on. The HEXDECK is using its radio.')},400);
canvas.addEventListener('pointerdown',e=>{e.preventDefault();if(off)return;const r=canvas.getBoundingClientRect(),x=e.clientX-r.left,y=e.clientY-r.top;
 mark.style.left=x+'px';mark.style.top=y+'px';mark.className='';void mark.offsetWidth;mark.className='on';
 fetch('/tap',{method:'POST',headers:{'X-HexDeck':'1','Content-Type':'text/plain'},body:(x*1280/r.width|0)+' '+(y*720/r.height|0)}).catch(()=>{})});
document.addEventListener('contextmenu',e=>e.preventDefault());
</script></body></html>)html";
}
