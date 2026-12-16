// SPDX-License-Identifier: GPL-3.0-only
// Boot and exercise the exact host and every module staged for Pages.
const fs=require('node:fs');
const assert=require('node:assert/strict');
const crypto=require('node:crypto');
const Instrument=require('../_site/engine.js');
const catalog=require('../_site/releases.json');
assert(catalog.length);
for(const {file,sha256,tag} of catalog){
  const bytes=fs.readFileSync(__dirname+'/../_site/modules/'+file);
  assert.equal(crypto.createHash('sha256').update(bytes).digest('hex'),sha256);
  const synth=new Instrument(bytes);
  synth.render(90);
  assert(synth.screen().some((x,i)=>i%4!==3 && x>50),'blank display');
  synth.render(1400);
  synth.input('button',10,1);
  synth.input('button',10,0);
  const demo=synth.render(420);
  assert(demo.some(x=>Math.abs(x)>100),'silent demo');
  synth.input('button',10,1);
  synth.input('button',10,0);
  synth.render(140);
  const before=synth.screen();
  synth.input('knob',1,1);
  synth.render(80);
  assert(!Buffer.from(before).equals(Buffer.from(synth.screen())),'unchanged LCD');
  synth.input('note',7,1);
  const sound=synth.render(90);
  synth.input('note',7,0);
  synth.render(30);
  assert(sound.some(x=>Math.abs(x)>100),'silent key');
  synth.input('clear');
  synth.e.rfm1_shutdown();
  console.log(tag,'display, demo, encoder and note passed');
}
