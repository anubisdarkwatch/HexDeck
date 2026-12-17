import {images} from './images.js';
export function selectImage(board,chip,rev){
  if(chip!=='ESP32-P4') throw Error('Select the ESP32-P4 port. No firmware was written.');
  const item=images.find(i=>i.board===board && Number.isInteger(rev) && rev>=i.min && rev<=i.max);
  if(!item)throw Error('Unsupported P4 revision for this board. No firmware was written.');
  return item;
}
export async function validate(item,bytes){
  const digest=await crypto.subtle.digest('SHA-256',bytes);
  const hash=Array.from(new Uint8Array(digest),b=>b.toString(16).padStart(2,'0')).join('');
  if(bytes.length!==item.size || hash!==item.sha || bytes[8192]!==233 || bytes[65536]!==233 || bytes[65548]!==18)
    throw Error('Firmware verification failed. Reload the page before trying again.');
}
export async function program(loader,item,data,md5,progress){
  await validate(item,data);
  const rev=await loader.chip.getChipRevision(loader);
  if(selectImage(item.board,loader.chip.CHIP_NAME,rev)!==item)throw Error('Chip changed. Reconnect to check revision.');
  let hashed=false;
  await loader.writeFlash({
    fileArray:[{data,address:0}],flashSize:'keep',flashMode:'keep',flashFreq:'keep',
    eraseAll:false,compress:true,
    calculateMD5Hash:image=>{hashed=true;return md5(image)},
    reportProgress:(_,written,total)=>progress(Math.min(99,Math.floor(written*100/total)))
  });
  if(!hashed)throw Error('Device verification was unavailable.');
  progress(100);
}
