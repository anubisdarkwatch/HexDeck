// The page for the first password, in Chromium. node setup.js. Needs Playwright.
const {chromium}=require('playwright'),assert=require('assert'),http=require('http'),fs=require('fs');
(async()=>{
 const got=[];
 const s=http.createServer((q,r)=>{if(q.method!=='POST'){r.writeHead(200,{'Content-Type':'text/html'});return r.end(fs.readFileSync(__dirname+'/../app/setup.html'))}
  let b='';q.on('data',d=>b+=d);q.on('end',()=>{got.push([q.url,q.headers['x-hexdeck'],b]);if(b==='hexdeck-setup'){r.writeHead(400);return r.end('same')}r.end('ok')})}).listen(8141);
 const b=await chromium.launch(),p=await b.newPage({viewport:{width:390,height:780}});
 await p.goto('http://localhost:8141/');
 const send=async v=>{await p.fill('#pass',v);await p.click('#go');await p.waitForTimeout(200);return p.innerText('#note')};
 assert.match(await send('pässword1'),/plain letters/);assert.equal(got.length,0);
 assert.match(await send('hexdeck-setup'),/different password/);
 assert.match(await send('reed & papyrus'),/Saved/);assert.deepEqual(got[1],['/password','1','reed & papyrus']);
 if(process.argv[2])await p.screenshot({path:process.argv[2]+'/setup.png'});
 console.log('first password page ok');await b.close();s.close();process.exit(0);
})().catch(e=>{console.error(e);process.exit(1)});
