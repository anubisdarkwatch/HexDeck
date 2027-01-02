// A made-up portable C5 on a PC: serves the app and plays the radio, two scanners included.
// node fake.js <directory from app/build.sh> [port]     then open http://localhost:<port>/
const http=require('http'),fs=require('fs'),path=require('path'),crypto=require('crypto');
exports.start=(dir,port=8130)=>{
 const types={'.html':'text/html','.js':'text/javascript','.wasm':'application/wasm'};
 const log=[]; let client=null, adverts=false, looking=false, scanning=null;
 const mac=s=>s.split(':').map(x=>parseInt(x,16));
 const name=(s,n)=>{const b=Buffer.alloc(n);b.write(s);return [...b]};
 const near=[{mac:[1,0xea,0xee,1,2,0xc2],name:'DevKit',rssi:-48},{mac:[2,0x82,0x93,1,2,0xc2],name:'T-Dongle',rssi:-55}];
 const slots=[0,1,2].map(()=>({paired:0,mac:[0,0,0,0,0,0],type:0,name:'',link:0,half:0}));
 const nets=[['10:7B:44:00:00:01',6,-41,3,'Pharaoh 2G'],['10:7B:44:00:00:02',36,-52,3,'Pharaoh 5G'],['A4:2B:B0:11:22:33',11,-67,0,'Oasis Cafe'],['A4:2B:B0:11:22:34',149,-71,6,'']];
 const frame=b=>{b=Buffer.from(b);const h=b.length<126?Buffer.from([0x82,b.length]):Buffer.from([0x82,126,b.length>>8,b.length&255]);if(client)client.write(Buffer.concat([h,b]))};
 const say=(i,line)=>frame([76,i,...Buffer.from(line+'\n')]);
 const status=()=>{const b=[83];for(const s of slots)b.push(s.paired,s.paired?s.link:0,0,0,0,1,0,0,206,...s.mac,s.type,...name(s.name,12));
  if(looking)for(const n of near)if(!slots.some(s=>s.paired&&s.mac+''===n.mac+''))b.push(...n.mac,1,...name(n.name,12),n.rssi&255);frame(b)};
 const results=(list,last)=>{const b=[last?87:119,0];for(const [m,c,r,a,n] of list)b.push(...mac(m),c,r&255,a,0,n.length,...Buffer.from(n));frame(b)};
 const told=b=>{log.push(b);const t=String.fromCharCode(b[0]);
  if(t==='b')adverts=!!b[1];
  if(t==='k')looking=!!b[1];
  if(t==='x'){clearTimeout(scanning)}
  if(t==='w'){const only=b[4]?[...b.subarray(5,11)]+'':null;const l=nets.filter(n=>(!b[1]||n[1]===b[1])&&(!only||mac(n[0])+''===only));
   if(only)scanning=setTimeout(()=>results(l,true),150);else{results(l.slice(0,2),false);scanning=setTimeout(()=>results(l.slice(2),true),900)}}
  if(t==='p')for(let i=0,o=1;i<3;i++,o+=20){const s=slots[i];s.paired=b[o];s.mac=[...b.subarray(o+1,o+7)];s.type=b[o+7];s.name=b.subarray(o+8,o+20).toString().replace(/\0.*/s,'');s.link=1;if(s.paired)setTimeout(()=>{s.link=2;status()},500)}
  if(t==='l'){const s=slots[b[1]],text=b.subarray(2).toString().trim();let m;
   if(m=text.match(/^HXS1 SHARE (\d)/))s.half=+m[1];
   if(m=text.match(/^HXS1 SCAN (\d+)/)){const seq=m[1],mine=nets.filter(n=>!s.half||(s.half===1)===(n[1]<15));setTimeout(()=>{say(b[1],'HXS1 BEGIN '+seq);for(const [a,c,r,x,n] of mine)say(b[1],`HXS1 AP ${a.toLowerCase()} ${c} ${r+(b[1]?-3:0)} ${x} ${Buffer.from(n).toString('hex')||'-'}`);say(b[1],`HXS1 END ${seq} ${mine.length}`)},700)}
   if(m=text.match(/^HXS1 MODE (\w+)/))s.mode=m[1]}
 };
 const advert=(m,random,rssi,hex)=>{const p=Buffer.from(hex,'hex');return [...m,random?1:2,rssi&255,p.length,...p]};
 let ticket='',given=0;
 const server=http.createServer((q,r)=>{if(q.url==='/ticket'){if(!q.headers['x-hexdeck']){r.writeHead(403);return r.end()}++given;ticket=crypto.randomBytes(8).toString('hex');return r.end(ticket)}
  const f=q.url==='/'?'index.html':q.url.slice(1);
  if(!/^[\w.]+$/.test(f)||!fs.existsSync(path.join(dir,f))){r.writeHead(404);return r.end()}
  r.writeHead(200,{'Content-Type':types[path.extname(f)]||'text/plain'});r.end(fs.readFileSync(path.join(dir,f)))});
 server.on('upgrade',(q,sock)=>{
  sock.write('HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: '+crypto.createHash('sha1').update(q.headers['sec-websocket-key']+'258EAFA5-E914-47DA-95CA-C5AB0DC85B11').digest('base64')+'\r\n\r\n');
  let buf=Buffer.alloc(0);sock.on('error',()=>{});sock.on('close',()=>{if(client===sock)client=null});
  sock.on('data',d=>{buf=Buffer.concat([buf,d]);for(;;){if(buf.length<6)return;let n=buf[1]&127,o=2;if(n===126){n=buf.readUInt16BE(2);o=4}if(buf.length<o+4+n)return;
   const k=buf.subarray(o,o+4),b=Buffer.from(buf.subarray(o+4,o+4+n));for(let i=0;i<n;i++)b[i]^=k[i&3];const op=buf[0]&15;buf=buf.subarray(o+4+n);if(op===2&&n){if(b[0]===116){if(!ticket||b.subarray(1).toString()!==ticket)return sock.destroy();ticket='';client=sock;adverts=looking=false;frame([68]);status()}else if(client===sock)told(b)}if(op===8)sock.end()}})});
 const timer=setInterval(()=>{status();slots.forEach((s,i)=>{if(s.paired&&s.link===2){say(i,`HXS1 HELLO ${s.name} 2.9.0 2.4+5 modes names cams wave fpv share`);if(s.mode==='SNIFF')say(i,'HXS1 STAT 6 40 0');
  if(s.mode==='ZIGBEE'){for(let c=11;c<27;c++)if(!s.half||(s.half===1)===(c<19))say(i,`HXS1 ZB ${c} ${c===15||c===25?9:0} ${c===15?-48:c===25?-61:-93}`);if(s.half!==2)say(i,'HXS1 ZN 1a62 15 0000 -48 Z');if(s.half!==1)say(i,'HXS1 ZN face 25 2c01 -61 T')}}})},1000);
 const air=setInterval(()=>{if(adverts)frame([66,...advert([0xd0,1,2,3,4,5],true,-50,'1eff4c001219'+'00'.repeat(25)),...advert([0x10,0x7b,0x44,9,9,9],false,-62,'02010605094e696c65')])},300);
 server.listen(port);
 return {log,slots,tickets:()=>given,cut:()=>client&&client.destroy(),stop(){clearInterval(timer);clearInterval(air);if(client)client.destroy();server.close()}};
};
if(require.main===module)exports.start(process.argv[2],+process.argv[3]||8130);
