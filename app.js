import {images} from './images.js?v=22';
import {flashProtected,program,selectImage} from './installer.js?v=22';
const $=s=>document.querySelector(s);
const boards={lily:'LILYGO T-Display-P4 AMOLED',tab:'M5Stack Tab5',crow:'Elecrow CrowPanel Advanced 5″ P4',sticky:'Seeed reTerminal Sticky',pocket:'Seeed XIAO 1.47″ Touch Display',s3:'ESP32-8048S043 4.3″',
  s5:'ESP32-8048S050 5″',s7:'ESP32-8048S070 7″',cyd:'ESP32-2432S028R 2.8″ CYD',cyd32:'ESP32-2432S032 3.2″ CYD',core2:'M5Stack Core2',cores3:'M5Stack CoreS3',
  c5dongle:'LilyGO T-Dongle-C5',c5xiao:'Seeed XIAO ESP32C5',c5devkit:'ESP32-C5-DevKitC-1',h2:'ESP32-H2 module',
  p5dongle:'Portable T-Dongle-C5',p5devkit:'Portable ESP32-C5-Zero or DevKitC-1',p5xiao:'Portable XIAO ESP32C5'};
// The Sunton S3 boards share one UI, as do the HEXDECK Lite boards. The C5
// scanners show the T-Dongle-C5's own screen, and the H2 its usual host.
const art={s5:'s3',s7:'s3',cyd:'lite',cyd32:'lite',core2:'lite',cores3:'lite',c5dongle:'c5',c5xiao:'c5',c5devkit:'c5',p5dongle:'c5',p5xiao:'c5',p5devkit:'c5',h2:'crow'};
const chipOf=b=>images.find(i=>i.board===b).chip;
// esptool-js gives the original ESP32 a plain revision number (0-3).
const revNum=(chip,rev)=>chip==='ESP32'?String(rev):Math.floor(rev/100)+'.'+String(rev%100).padStart(2,'0');
const revText=(chip,rev)=>chip.replace('ESP32-','')+' rev '+revNum(chip,rev);
const modal=$('#modal'),button=$('#connect'),status=$('#status'),progress=$('#progress');
// Read the board from the radios: browsers can restore a checked radio after
// a reload without firing change, which would leave a stale board selected.
const checkedBoard=()=>document.querySelector('input[name=board]:checked')?.value||'lily';
let board=checkedBoard(),scene='menu',busy=false;
function update(){
  $('#device').className='device '+(art[board]||board);
  const name=art[board]||board;
  // The opening plays, except on the scanner and e-paper pages and for people who prefer less motion.
  const plays=scene==='splash' && !['c5','sticky'].includes(name) && !matchMedia('(prefers-reduced-motion: reduce)').matches;
  $('#preview').src='assets/'+name+'-'+scene+(plays?'.webp':'.png');
  $('#preview').alt=boards[board]+' '+scene+' preview';
  document.querySelectorAll('[data-scene]').forEach(b=>b.setAttribute('aria-pressed',b.dataset.scene===scene));
}
function tell(msg,kind=''){status.textContent=msg;status.dataset.kind=kind}
function ready(){
  progress.hidden=true;
  if(!navigator.serial)tell('USB flashing needs desktop Chrome or Edge. You can still download the BIN.','error');
  else tell('Ready to connect');
}
ready();
document.addEventListener('change',e=>{if(e.target.name==='board'){board=checkedBoard();update();ready()}});
addEventListener('pageshow',()=>{board=checkedBoard();update()});
document.querySelectorAll('[data-scene]').forEach(b=>b.onclick=()=>{scene=b.dataset.scene;update()});
function show(name,title){
  for(const id of ['guideBody','downloads','confirmBody'])$('#'+id).hidden=id!==name;
  $('#title').textContent=title;
  modal.returnValue='';
  modal.showModal();
}
$('#guide').onclick=()=>show('guideBody','Flash guide');
$('#close').onclick=()=>modal.close('cancel');
$('#download').onclick=()=>{
  board=checkedBoard();update();
  const d=$('#downloads');
  d.replaceChildren();
  const title=document.createElement('p');title.textContent=boards[board];d.append(title);
  for(const item of images.filter(i=>i.board===board)){
    const a=document.createElement('a');
    a.textContent=(item.chip==='ESP32-P4'?revText(item.chip,item.min)+'–'+revText(item.chip,item.max).split(' rev ')[1]:item.chip)+' · v'+item.version+' BIN';
    a.href='firmware/'+item.file;a.download=item.file;d.append(a);
  }
  const hint=document.createElement('p');hint.textContent=(chipOf(board)==='ESP32-P4'?(board==='crow'?'V1.x boards take the first file, V2.0 boards the second. ':'Choose the silicon revision reported by esptool. '):'')+'Flash one merged BIN at 0x0. This resets internal settings.';d.append(hint);
  show('downloads','Manual download');
};
function confirmBoard(item,rev){
  $('#target').textContent=boards[board]+' · HEXDECK v'+item.version+' · '+item.chip+' rev '+revNum(item.chip,rev);
  $('#install').onclick=()=>modal.close('install');
  show('confirmBody','Confirm installation');
  return new Promise(resolve=>modal.addEventListener('close',()=>resolve(modal.returnValue==='install'),{once:true}));
}
function lock(on){
  busy=on;
  for(const el of [button,$('#boards'),$('#lite'),$('#c5'),$('#portable'),$('#guide'),$('#download')])el.disabled=on;
  $('#connect span').textContent=on?'Working…':'Connect device';
}
window.addEventListener('beforeunload',e=>{if(busy){e.preventDefault();e.returnValue=''}});
button.onclick=async()=>{
  if(busy)return;
  if(!navigator.serial){show('guideBody','USB browser support');return}
  let transport,loader,connected=false,port;
  lock(true);progress.hidden=true;
  try{
    board=checkedBoard();update();
    const chip=chipOf(board);
    tell('Choose the '+chip+' USB port…','busy');
    port=await navigator.serial.requestPort();
    const {ESPLoader,Transport,md5}=await import('./serial.js?v=22');
    transport=new Transport(port,false);
    const terminal={clean(){},write(){},writeLine(){}};
    loader=new ESPLoader({transport,baudrate:460800,terminal});
    tell('Reading chip revision…','busy');
    await loader.main();
    connected=true;
    if(loader.secureDownloadMode || loader.chip.CHIP_NAME!==chip) throw Error('An unlocked '+chip+' is required. Nothing written.');
    if(await flashProtected(loader))throw Error("Protected flash is unsupported. Nothing written.");
    const rev=await loader.chip.getChipRevision(loader);
    const item=selectImage(board,loader.chip.CHIP_NAME,rev);
    const capacity=await loader.detectFlashSize();
    if(!capacity || loader.flashSizeBytes(capacity)<item.flash*1024*1024)throw Error('Could not confirm '+item.flash+' MB of flash. Nothing written.');
    tell('Check the selected device','busy');
    if(!await confirmBoard(item,rev)){tell('Cancelled. No firmware written.');return}
    tell('Checking the firmware checksum…','busy');
    const r=await fetch('firmware/'+item.file,{cache:'no-store'});
    if(!r.ok)throw Error('Firmware unavailable. Reload and try again.');
    const data=new Uint8Array(await r.arrayBuffer());
    progress.value=0;progress.hidden=false;
    await program(loader,item,data,md5,percent=>{
      progress.value=percent;
      tell(percent>=99?'Verifying flash…':'Writing firmware · '+percent+'%','busy');
    });
    tell('Verified. Press RESET if the board stays in boot mode.','done');
  }catch(e){
    progress.hidden=true;
    if(e.name==='NotFoundError')tell('Port selection cancelled.');
    else tell((e.message||'Connection failed.')+' See Flash guide.','error');
  }finally{
    if(connected)try{await loader.after('hard_reset')}catch{}
    if(transport)try{await transport.disconnect()}catch{}
    if(port?.readable)try{await port.close()}catch{}
    lock(false);
  }
};
const canvas=$('#rain'),ctx=canvas.getContext('2d'),atlas=new Image();
const motion=$('#motion');
let enabled=!matchMedia('(prefers-reduced-motion: reduce)').matches,timer;
const gilded=document.createElement('canvas');
function gild(){
  gilded.width=atlas.naturalWidth;gilded.height=atlas.naturalHeight;
  const g=gilded.getContext('2d');g.filter='hue-rotate(38deg) saturate(1.05) brightness(1.08)';g.drawImage(atlas,0,0);
}
function draw(){
  const w=canvas.width,h=canvas.height,rows=Math.ceil(h/30);
  ctx.clearRect(0,0,w,h);
  const tick=performance.now()/1000;
  for(let x=4,i=0;x<w;x+=27,i++){
    for(let d=0;d<2;d++){
      const k=i*2+d,speed=2.2+(k*7%5)*.45,trail=12+(k*5%9);
      const head=Math.floor((tick*speed+k*17.3+d*rows*.55)%(rows+trail+6));
      for(let j=0;j<trail;j++){
        const row=head-j;
        if(row<0)break;
        if(row>rows)continue;
        const g=((i*41+row*13+d*7)%48)*24;
        ctx.globalAlpha=j?(1-j/trail)*.55:.95;
        ctx.drawImage(j?atlas:gilded,g,0,24,24,x,row*30,21,21);
      }
    }
  }
}
function animate(){
  clearInterval(timer);
  canvas.width=innerWidth;canvas.height=innerHeight;
  motion.setAttribute('aria-pressed',String(enabled));
  if(enabled && atlas.naturalWidth){draw();timer=setInterval(draw,110)}
}
atlas.onload=()=>{gild();animate()};atlas.src='assets/glyphs.png';
motion.onclick=()=>{enabled=!enabled;animate()};
window.addEventListener('resize',animate);
