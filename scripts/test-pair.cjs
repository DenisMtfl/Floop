// SPDX-License-Identifier: GPL-3.0-only
// Side-by-side playback and saved projects, on the newest staged module.
const fs=require('node:fs');
const assert=require('node:assert/strict');
const Instrument=require('../_site/engine.js');
const catalog=require('../_site/releases.json');
const load=i=>fs.readFileSync(__dirname+'/../_site/modules/'+catalog[i].file);
const tap=(s,id)=>{s.input('button',id,1);s.input('button',id,0);s.render(200);};

const alone=new Instrument(load(0)), old=new Instrument(load(Math.min(1,catalog.length-1)));
const pair=new Instrument.Pair([new Instrument(load(0)),new Instrument(load(Math.min(1,catalog.length-1)))]);
for(const s of [alone,old,pair]){s.render(1500);s.input('button',10,1);s.input('button',10,0);}
const same=(a,b)=>Buffer.from(a.buffer).equals(Buffer.from(b.buffer));
for(let i=0;i<40;i++){
  const a=alone.render(16), b=old.render(16);
  if(i===20)pair.select(1);
  const p=pair.render(16);
  if(i!==20)assert(same(p,i<20?a:b),'block '+i+' differs from the release on its own');
}

// SAVE, then start again from the stored flash.
const first=new Instrument(load(0));
first.render(1500);
const bpm=first.e.floop_bpm(), before=first.e.rfm1_flash_dirty();
first.input('knob',1,9);
first.render(200);
assert.equal(first.e.floop_bpm(),bpm+9);
tap(first,7);
for(let i=0;i<20&&first.e.floop_bpm;i++)first.render(200);
if(first.e.rfm1_flash_dirty()===before){tap(first,7);for(let i=0;i<20;i++)first.render(200);}
assert(first.e.rfm1_flash_dirty()>before,'SAVE did not write the flash');
const second=new Instrument(load(0),first.flash());
second.render(1500);
assert.equal(second.e.floop_bpm(),bpm+9,'the project did not come back');
assert.equal(new Instrument(load(0),new Uint8Array(5)).render(90).length,90*256,'a damaged image must start blank');
console.log(catalog[0].tag,'side by side, SAVE and restore passed');
