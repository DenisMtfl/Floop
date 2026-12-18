// SPDX-License-Identifier: GPL-3.0-only
// Exercise the catalog refresh independently of the audio worker.
const assert=require('node:assert/strict');
const vm=require('node:vm');
const fs=require('node:fs');
const player=fs.readFileSync(__dirname+'/../play/player.js','utf8');
const item=tag=>({tag,file:tag+'.rfm1',sha256:'a'.repeat(64)});
let data=[item('v2'),item('v1')],boots=0,updates=0,requests=0;
const select={replaceChildren(...options){this.value=options[0].value;updates++;}};
const ctx={select,AbortSignal,releases:[],location:{hash:'#v1'},
  document:{addEventListener(_,fn){this.refresh=fn;}},
  window:{setInterval(fn,ms){assert.equal(ms,120000);this.tick=fn;}},
  Option:class{constructor(label,value){this.value=value;}},
  loadRelease(){boots++;},status(){throw Error('unexpected status change');},
  async fetch(){requests++;return {ok:true,json:async()=>data.slice()};}};
(async()=>{
  await vm.runInNewContext(player.slice(player.indexOf('let catalogBusy=')),ctx);
  assert.equal(select.value,'v1');
  data.unshift(item('v3'));
  await Promise.all([ctx.document.refresh(),ctx.window.tick()]);
  assert.equal(requests,2);
  assert.equal(ctx.releases[0].tag,'v3');
  assert.equal(select.value,'v1');
  await ctx.window.tick();
  assert.equal(updates,2);
  ctx.document.hidden=true;
  await ctx.window.tick();
  assert.equal(requests,3);
  ctx.document.hidden=false;
  data=[item('v4')];
  await ctx.document.refresh();
  assert.equal(select.value,'v1');
  ctx.fetch=async()=>{throw Error('offline');};
  await ctx.window.tick();
  assert.equal(ctx.releases[0].tag,'v4');
  assert.equal(boots,1);
  console.log('Catalog refresh preserves the running release');
})().catch(err=>{console.error(err);process.exitCode=1;});
