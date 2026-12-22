import {images} from './images.js?v=11';
export function selectImage(board,chip,rev){
  const expected=images.find(i=>i.board===board);
  if(!expected)throw Error('Unknown board. No firmware was written.');
  if(chip!==expected.chip) throw Error('Select the '+expected.chip+' port. No firmware was written.');
  const item=images.find(i=>i.board===board && i.chip===chip && Number.isInteger(rev) && rev>=i.min && rev<=i.max);
  if(!item)throw Error('Unsupported '+chip.replace('ESP32-','')+' revision for this board. No firmware was written.');
  return item;
}
export async function validate(item,bytes){
  const digest=await crypto.subtle.digest('SHA-256',bytes);
  const hash=Array.from(new Uint8Array(digest),b=>b.toString(16).padStart(2,'0')).join('');
  if(bytes.length!==item.size || hash!==item.sha || bytes[item.boot]!==233 || bytes[65536]!==233 || bytes[65548]!==item.chipId)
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
// The original ESP32 ROM has no GET_SECURITY_INFO command (it answers with
// status 255), so read its eFuses directly, as esptool does for that chip.
const ESP32_EFUSE=0x3FF5A000;
export async function flashProtected(loader){
  if(loader.chip.CHIP_NAME==='ESP32'){
    const cryptCnt=(await loader.readReg(ESP32_EFUSE)>>>20)&0x7F;  // FLASH_CRYPT_CNT
    const secureBoot=(await loader.readReg(ESP32_EFUSE+0x18)>>>4)&1; // ABS_DONE_0
    return cryptCnt!==0 || secureBoot!==0;
  }
  const security=await loader.getSecurityInfo();
  return Boolean(security.parsedFlags.SECURE_BOOT_EN) || security.flashCryptCnt!==0;
}
