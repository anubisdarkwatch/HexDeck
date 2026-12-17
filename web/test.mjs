import assert from 'node:assert/strict';
import {readFile} from 'node:fs/promises';
import {createHash} from 'node:crypto';
import {images} from '../docs/images.js';
import {ESPLoader,md5,Transport} from '../docs/serial.js';
import {program,selectImage} from '../docs/installer.js';
assert.equal(typeof ESPLoader,'function');assert.equal(typeof Transport,'function');
for(const item of images){
  const data=new Uint8Array(await readFile(new URL('../docs/firmware/'+item.file,import.meta.url)));
  let writes=0;
  const device={chip:{CHIP_NAME:'ESP32-P4',getChipRevision:async()=>item.min},
    async writeFlash(opts){
      writes++;assert(!opts.eraseAll);
      assert.equal(opts.fileArray[0].address,0);
      assert.equal(opts.calculateMD5Hash(opts.fileArray[0].data),createHash('md5').update(data).digest('hex'));
      opts.reportProgress(0,50,100);
    }};
  const updates=[];
  await program(device,item,data,md5,n=>updates.push(n));
  assert.deepEqual(updates,[50,100]);
  device.chip.getChipRevision=async()=>300;
  await assert.rejects(program(device,item,data,md5,()=>{}),/Unsupported/);
  data[5000]^=1;
  await assert.rejects(program(device,item,data,md5,()=>{}),/verification failed/);
  assert.equal(writes,1);
}
for(const bad of [0,200,300,400,NaN,undefined])assert.throws(()=>selectImage('lily','ESP32-P4',bad));
assert.throws(()=>selectImage('tab','ESP32-P4',301));
assert.throws(()=>selectImage('lily','ESP32-C6',1));
console.log('Board, revision, image integrity, offset and mock write tests passed.');
