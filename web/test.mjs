import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {createHash} from 'node:crypto';
import {images} from '../docs/images.js?v=20';
import {ESPLoader,md5,Transport} from '../docs/serial.js';
import {flashProtected,program,selectImage} from '../docs/installer.js?v=20';
assert.equal(typeof ESPLoader,'function');assert.equal(typeof Transport,'function');
assert.deepEqual(new Set(images.map(i=>i.board)),new Set(['lily','tab','crow','h2','sticky','pocket','s3','s5','s7','cyd','cyd32','core2','cores3','c5xiao','c5devkit','c5dongle','p5xiao','p5devkit','p5dongle']));
for(const i of images)assert.equal(i.flash,{cyd:4,cyd32:4,c5devkit:4,p5devkit:4,h2:4,c5xiao:8,p5xiao:8}[i.board]||16,i.file);
for(const item of images){
  const data=new Uint8Array(await readFile(new URL('../docs/firmware/'+item.file,import.meta.url)));
  assert.equal(createHash('sha256').update(data).digest('hex'),item.sha,item.file);
  let writes=0;
  const device={chip:{CHIP_NAME:item.chip,getChipRevision:async()=>item.min},
    async writeFlash(opts){
      writes++;assert(!opts.eraseAll);
      assert.equal(opts.fileArray[0].address,0);
      assert.equal(opts.calculateMD5Hash(opts.fileArray[0].data),createHash('md5').update(data).digest('hex'));
      opts.reportProgress(0,50,100);
    }};
  const updates=[];
  await program(device,item,data,md5,n=>updates.push(n));
  assert.deepEqual(updates,[50,100]);
  device.chip.getChipRevision=async()=>item.max+1;
  await assert.rejects(program(device,item,data,md5,()=>{}),/Unsupported/);
  device.chip.getChipRevision=async()=>item.min;
  device.chip.CHIP_NAME=item.chip==='ESP32-P4'?'ESP32-S3':'ESP32-P4';
  await assert.rejects(program(device,item,data,md5,()=>{}),/Select the/);
  device.chip.CHIP_NAME=item.chip;
  data[5000]^=1;
  await assert.rejects(program(device,item,data,md5,()=>{}),/verification failed/);
  assert.equal(writes,1);
}
for(const bad of [0,200,300,400,NaN,undefined])assert.throws(()=>selectImage('lily','ESP32-P4',bad));
assert.throws(()=>selectImage('tab','ESP32-P4',301));
assert.throws(()=>selectImage('lily','ESP32-C6',1));
assert.throws(()=>selectImage('s3','ESP32-P4',1),/ESP32-S3 port/);
assert.throws(()=>selectImage('s3','ESP32-S3',100));
assert.throws(()=>selectImage('cyd','ESP32-S3',0),/ESP32 port/);
assert.equal(selectImage('cyd','ESP32',3).board,'cyd');
assert.equal(selectImage('cyd32','ESP32',3).board,'cyd32');
assert.equal(selectImage('core2','ESP32',1).board,'core2');
assert.throws(()=>selectImage('cores3','ESP32',0),/ESP32-S3 port/);
assert.match(selectImage('crow','ESP32-P4',100).file,/V1\.x/);assert.match(selectImage('crow','ESP32-P4',302).file,/V2\.0/);
assert.throws(()=>selectImage('crow','ESP32-P4',200),/Unsupported/);
assert.equal(selectImage('h2','ESP32-H2',2).board,'h2');
assert.throws(()=>selectImage('h2','ESP32-P4',1),/ESP32-H2 port/);
assert.throws(()=>selectImage('nope','ESP32-S3',0),/Unknown board/);
assert.equal(selectImage('s3','ESP32-S3',2).board,'s3');
assert.equal(selectImage('sticky','ESP32-S3',2).board,'sticky');
assert.equal(selectImage('pocket','ESP32-S3',2).board,'pocket');
assert.throws(()=>selectImage('sticky','ESP32',0),/ESP32-S3 port/);
assert.equal(selectImage('c5dongle','ESP32-C5',100).board,'c5dongle');
assert.match(selectImage('p5dongle','ESP32-C5',100).file,/Portable-T-Dongle/);
assert.throws(()=>selectImage('c5xiao','ESP32-S3',0),/ESP32-C5 port/);
assert.throws(()=>selectImage('c5devkit','ESP32-C5',200),/Unsupported/);
// Original ESP32: eFuse reads, never GET_SECURITY_INFO (its ROM answers 255).
const esp32=(word0,word6)=>({chip:{CHIP_NAME:'ESP32'},
  readReg:async a=>a===0x3FF5A000?word0:a===0x3FF5A018?word6:assert.fail('unexpected register'),
  getSecurityInfo:async()=>assert.fail('ESP32 ROM has no security info command')});
assert.equal(await flashProtected(esp32(0,0)),false);
assert.equal(await flashProtected(esp32(1<<20,0)),true);
assert.equal(await flashProtected(esp32(0,1<<4)),true);
assert.equal(await flashProtected(esp32(0x000FFFFF,0xFFFFFFEF)),false);
const s3=(boot,cnt)=>({chip:{CHIP_NAME:'ESP32-S3'},getSecurityInfo:async()=>({parsedFlags:{SECURE_BOOT_EN:boot},flashCryptCnt:cnt})});
assert.equal(await flashProtected(s3(false,0)),false);
assert.equal(await flashProtected(s3(true,0)),true);
assert.equal(await flashProtected(s3(false,1)),true);
console.log('Board, chip, revision, image integrity, offset and mock write tests passed.');
