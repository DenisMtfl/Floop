// SPDX-License-Identifier: GPL-3.0-only
// Cross-check the Python packer with Floop's independent browser installer.
const assert=require('node:assert/strict');
const fs=require('node:fs');
const {crc16,enc,encArea,checkPackage}=require('../../source/sloop3/web/fwpkg.js');
const [file,areaFile,id]=process.argv.slice(2);
const raw=fs.readFileSync(file), area=fs.readFileSync(areaFile);
const blocks=[];
for(let i=0;i<20;i++){
  blocks.push(raw.subarray(i*48,i*48+47));
  assert.equal(raw[i*48+47],i<id.length?id.charCodeAt(i)+i+1:125);
}
const pkg=Buffer.concat([...blocks,raw.subarray(960)]);
assert.equal(checkPackage({pkg:Uint8Array.from(pkg)},0x980f),'');
const header=Buffer.from(pkg.subarray(0,64));
enc(header,0,64,65535);
assert.equal(header.readUInt16LE(8),2);
assert.equal(header.readUInt32LE(4),pkg.length);
for(const [i,type] of [0,100].entries()){
  const entry=Buffer.from(pkg.subarray(64+i*80,144+i*80));
  enc(entry,0,80,65535);
  assert.equal(entry.readUInt16LE(0),type);
  const at=entry.readUInt32LE(8),n=entry.readUInt32LE(12);
  assert.equal(at,i?0x78400:0x400);
  const data=pkg.subarray(at,at+n);
  assert.equal(data.length,n);
  assert.equal(crc16(data),entry.readUInt16LE(4));
  if(!i){
    assert.equal(n,0x78000);
    assert.deepEqual(Buffer.from(encArea(data.subarray(0x4000,0x4000+area.length),0x980f)),area);
    assert(data.subarray(0x4000+area.length).every(x=>x===255));
  }else{
    assert.equal(data.readUInt32LE(40),0x01c0a800);
    assert.equal(data.readUInt32LE(8)+32,n);
    assert.equal(crc16(data.subarray(32)),data.readUInt16LE(2));
    for(const o of [0,32])assert.equal(crc16(data.subarray(o+2,o+32)),data.readUInt16LE(o));
  }
}
console.log('Verified FWSC identity, both entries, loader and exact application including sample bank');
