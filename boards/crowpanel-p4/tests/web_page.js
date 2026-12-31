// Runs the Web UI page in Chromium against a made-up HEXDECK: the picture has to
// stand upright for each way a panel can be mounted, and taps have to arrive.
// node web_page.js <directory>. Needs Playwright.
const {chromium}=require('playwright'),assert=require('assert'),http=require('http'),fs=require('fs');
(async()=>{
 const src=fs.readFileSync(__dirname+'/../firmware/HexDeck/WebPage.h','utf8'),page=src.match(/R"html\(([\s\S]*)\)html"/)[1];
 let turn=0,pics={},stall=false,taps=[],gone=false;
 const s=http.createServer((q,r)=>{
  if(q.url.startsWith('/tap')){let b='';q.on('data',d=>b+=d);q.on('end',()=>{taps.push([b,q.headers['x-hexdeck']]);r.end('ok')});return}
  if(q.url==='/frame'){if(gone){r.writeHead(403);return r.end()}if(stall)return;r.writeHead(200,{'Content-Type':'image/jpeg','X-Turn':String(turn)});return r.end(pics[turn])}
  r.writeHead(200,{'Content-Type':'text/html'});r.end(page)}).listen(8140);
 const b=await chromium.launch(),p=await b.newPage({viewport:{width:1280,height:720}}),errors=[];
 p.on('pageerror',e=>errors.push(e.message));
 // The picture: red at the top left, green top right, blue bottom left, white bottom right.
 for(const t of [0,1,3])pics[t]=Buffer.from((await p.evaluate(t=>{const c=document.createElement('canvas');c.width=t?720:800;c.height=t?1280:480;const x=c.getContext('2d');
  if(t===1){x.translate(720,0);x.rotate(Math.PI/2)}if(t===3){x.translate(0,1280);x.rotate(-Math.PI/2)}if(!t)x.scale(800/1280,480/720);
  [['red',0,0],['lime',640,0],['blue',0,360],['white',640,360]].forEach(([f,a,b])=>{x.fillStyle=f;x.fillRect(a,b,640,360)});return c.toDataURL('image/jpeg',.9).split(',')[1]},t)),'base64');
 await p.goto('http://localhost:8140/?k=abc');
 for(const t of [0,1,3]){turn=t;await p.waitForTimeout(500);
  const got=await p.evaluate(()=>[[100,100],[1180,100],[100,620],[1180,620]].map(([x,y])=>[...document.getElementById('screen').getContext('2d').getImageData(x,y,1,1).data.slice(0,3)].map(v=>v>128?1:0).join('')));
  assert.deepEqual(got,['100','010','001','111'],'turn '+t)}
 assert.equal(p.url(),'http://localhost:8140/');                      // the key does not stay in the address bar
 await p.mouse.click(640,360);await p.waitForTimeout(200);assert.deepEqual(taps,[['640 360','1']]);
 stall=true;await p.waitForTimeout(2600);assert.match(await p.locator('#note').innerText(),/using its radio/);
 stall=false;await p.waitForTimeout(5500);assert(await p.locator('#note').isHidden());
 gone=true;await p.waitForTimeout(500);assert.match(await p.locator('#note').innerText(),/link has ended/);
 assert.deepEqual(errors,[]);console.log('Web UI page ok');await b.close();s.close();process.exit(0);
})().catch(e=>{console.error(e);process.exit(1)});
