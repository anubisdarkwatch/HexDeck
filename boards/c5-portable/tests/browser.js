// Runs the app in Chromium against fake.js. node browser.js <app directory> [picture directory]
// Needs Playwright.
const {chromium}=require('playwright'),assert=require('assert'),fs=require('fs'),path=require('path'),fake=require('./fake.js');
(async()=>{
 const [,,dir,out]=process.argv,c5=fake.start(dir,8130),b=await chromium.launch();
 const p=await b.newPage({viewport:{width:1280,height:720}}),errors=[];
 p.on('pageerror',e=>errors.push(e.message));p.on('console',m=>{if(m.type()==='error')errors.push(m.text())});
 const wait=ms=>p.waitForTimeout(ms),shot=async n=>{if(out)await p.screenshot({path:`${out}/${n}.png`})};
 const tap=async(x,y,ms=600)=>{await p.mouse.click(x*1.6,y*1.5);await wait(ms)};   // the firmware's 800 x 480 places
 await p.goto('http://localhost:8130/');await wait(1200);await shot('1-opening');await tap(400,200,1500);await shot('2-home');
 const kinds=()=>c5.log.map(f=>String.fromCharCode(f[0])).join('');
 // By itself: a survey, Bluetooth.
 await tap(100,150,1800);await shot('3-survey');assert(kinds().includes('w'));
 await tap(300,160,900);await shot('4-network');await tap(240,450,1500);await shot('5-finder');
 assert(c5.log.filter(f=>f[0]===119&&f[4]===1).length>2,'the finder asks for one network');
 await tap(700,450);
 await tap(600,330,1500);await shot('5b-zigbee-alone');assert(!c5.log.some(f=>f[0]===108),'nobody to ask');await tap(700,450);
 // Settings, C5 Link: pair both scanners, then a survey shared between them.
 await tap(700,455);await shot('6-settings');await tap(550,450,2500);await shot('7-link');
 await tap(560,150,1500);await tap(560,230,2500);await shot('8-linked');
 assert(c5.slots[0].paired&&c5.slots[1].paired,'both paired');
 await tap(700,450);await tap(100,150,2500);await shot('9-shared');
 assert(c5.log.some(f=>f[0]===108&&/SCAN/.test(f.toString())),'the scanners were asked');assert(c5.slots[0].half===1&&c5.slots[1].half===2,'they share');
 // Zigbee is a scanner's job: each takes half of the channels.
 await tap(80,450);await tap(600,330,4000);await shot('9a-zigbee');
 assert(c5.slots[0].mode==='ZIGBEE'&&c5.slots[1].mode==='ZIGBEE','both listen');
 assert(c5.log.some(f=>/ZIGBEE SCAN.*2 networks heard/s.test(f.toString())),'and the app lists what they hear');await tap(700,450);await tap(100,150,2500);
 // Bluetooth, the logger's file, and no joining of other networks.
 await tap(80,450);await tap(400,150,7500);await shot('9b-ble');assert(kinds().includes('b'));
 await tap(80,450);await tap(560,455);await shot('9c-field');
 await p.evaluate(()=>{window.kept=[];Hex.save=(n,t)=>kept.push([n,t])});await tap(200,330,900);await shot('9d-logger');await tap(150,450,13000);await shot('9e-logged');
 const kept=await p.evaluate(()=>kept);console.log(kept.map(k=>[k[0],k[1].split('\r\n').length]));assert(kept.length>=1&&/Pharaoh 5G/.test(kept[0][1]),'the round was offered as a file');
 await tap(700,450);await tap(200,130,900);await tap(300,450,900);await shot('9f-network');
 // The connection breaks and comes back.
 c5.cut();await wait(500);await shot('10-cut');await wait(2500);assert(await p.locator('#note').isHidden(),'back again');
 // A phone that slept: the connection looks open, but nothing came for a while.
 await p.evaluate(()=>{const now=Date.now;Date.now=()=>now()+6000;document.dispatchEvent(new Event('visibilitychange'));Date.now=now});
 await wait(2500);assert(c5.tickets()===3,'a new connection after sleep');assert(await p.locator('#note').isHidden(),'back after sleep');
 const shown=c5.log.filter(f=>'dnv'.includes(String.fromCharCode(f[0])));fs.writeFileSync(path.join(dir,'shown.txt'),shown.map(f=>f.toString('hex')).join('\n')+'\n');
 assert(shown.every(f=>f.length<=1024)&&shown.some(f=>/WI-FI SURVEY/.test(f))&&shown.some(f=>f[0]===110&&/Pharaoh 5G/.test(f))&&shown.some(f=>/SIGNAL FINDER/.test(f)),'told what the app shows');
 const v=await b.newPage({viewport:{width:390,height:780},deviceScaleFactor:2});if(out){c5.cut();await v.goto('http://localhost:8130/');await v.waitForTimeout(7000);await v.screenshot({path:`${out}/11-upright.png`})}
 assert.deepEqual(errors.filter(e=>!/WebSocket/.test(e)),[]);
 console.log('browser app ok');await b.close();c5.stop();process.exit(0);
})().catch(e=>{console.error(e);process.exit(1)});
