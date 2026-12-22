// SPDX-License-Identifier: GPL-3.0-only
// Boot and exercise the exact host and every module staged for Pages.
require('./test-catalog.cjs');
require('./test-pair.cjs');
const fs=require('node:fs');
const assert=require('node:assert/strict');
const crypto=require('node:crypto');
const Instrument=require('../_site/engine.js');
const catalog=require('../_site/releases.json');
assert(catalog.length);
for(const {file,sha256,tag} of catalog){
  // Retain every feature check on subsequent releases.
  const [major,minor,patch]=tag.slice(1).split('-')[0].split('.').map(Number);
  const since=(m,p)=>major>3 || (major===3 && (minor>m || (minor===m && patch>=p)));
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
  const bpm=synth.e.floop_bpm;
  if(since(8,4))assert(bpm&&synth.e.floop_track);
  synth.input('knob',bpm?0:1,1);
  synth.render(80);
  assert(!Buffer.from(before).equals(Buffer.from(synth.screen())),'unchanged LCD');
  synth.input('note',7,1);
  const sound=synth.render(90);
  assert(synth.lights()[14+7]>0,'C4 panel light');
  synth.input('note',7,0);
  synth.render(30);
  assert(sound.some(x=>Math.abs(x)>100),'silent key');
  synth.input('clear');
  if(since(7,0))assert(synth.e.floop_steps,'missing step readout');
  if(since(8,2))assert(synth.e.floop_notes,'missing piano roll readout');
  if(synth.e.floop_steps){
    function tap(kind,id,value=1){
      synth.input(kind,id,value);
      if(kind==='button'||kind==='note')synth.input(kind,id,0);
      synth.render(90);
    }
    tap('openSteps');
    assert.equal(synth.steps().track,2);
    tap('track',1,4);
    const kit=synth.steps();
    assert.equal(kit.track,6);
    assert(kit.drum && kit.count===16);
    tap('note',7); // white key 5
    assert.equal(synth.steps().hits,kit.hits^16);
    assert.equal(synth.lights()[14+7]===255,!!(synth.steps().hits&16),'step light');
    tap('button',10);
    assert(synth.steps().cursor>=0);
    tap('note',7);
    assert.equal(synth.steps().hits,kit.hits);
    for(const id of [4,12]){
      synth.input('button',id,1);
      synth.input('button',id,0);
    }
    synth.render(90);
    assert.equal(synth.steps().hits,kit.hits^16,'undo');
    tap('button',10);
    if(since(8,0))assert(synth.steps().hasTools,'missing pattern tools');
    if(synth.steps().hasTools){
      const before=synth.steps();
      tap('button',4);
      assert(synth.steps().tools,'EDIT opens tools');
      tap('note',0);
      assert.equal(synth.steps().track,1);
      tap('track',1,5);
      assert.equal(synth.steps().track,6);
      tap('button',4);
      assert.equal(synth.steps().hits,before.hits,'track selection changed kit');
      assert(!synth.steps().tools);
      if(since(8,1))assert(synth.steps().total,'missing zoom');
      if(synth.steps().total){
        for(const span of [8,4,2,1]){
          tap('knob',0,1);
          assert.equal(synth.steps().span,span);
        }
        tap('button',13);
        assert.equal(synth.steps().offset,1);
        tap('button',12);
        assert.equal(synth.steps().offset,0);
        assert.equal(synth.steps().hits,before.hits,'zoom must not edit a step');
        tap('note',7);
        assert.equal(synth.steps().offset,4);
        tap('note',7);
        tap('knob',0,-4);
        assert.equal(synth.steps().span,16);
        assert.equal(synth.steps().hits,before.hits);
        console.log(tag,'zoom 16 to 1, browse and refocus passed');
      }
    }
    tap('button',9);
    assert.equal(synth.steps(),null,'advanced editor');
    tap('openSteps');
    assert.equal(synth.steps().track,6);
    tap('button',6);
    assert.equal(synth.steps(),null,'home');
    assert.equal(synth.notes(),null);
    if(synth.e.floop_notes){
      tap('openSteps');
      tap('track',1,-4);
      const start=synth.steps();
      assert.equal(start.track,2);
      if(bpm){
        const initial=bpm();
        tap('knob',1,1);
        assert.equal(bpm(),initial+1);
        assert.equal(synth.steps().track,2);
        tap('knob',1,-1);
        for(const blocks of [1,8,35,74]){
          synth.input('button',9,1);
          synth.render(blocks);
          assert.equal(synth.steps()?.track,2,'SEQ flashed another page');
          synth.input('button',9,0);
          synth.render(90);
          assert(synth.notes(),'single SEQ tap must land on NOTES');
          tap('openSteps');
          assert.equal(synth.steps()?.track,2);
        }
        console.log(tag,'SEQ short taps and BPM passed');
      }
      tap('button',9);
      assert.equal(synth.steps(),null);
      const first=synth.notes();
      assert.equal(first.span,16);
      for(const span of [8,4,2,1]){
        const screen=synth.screen();
        tap('knob',0,1);
        assert.equal(synth.notes().span,span);
        assert.equal(synth.notes().step,first.step);
        assert(!Buffer.from(screen).equals(Buffer.from(synth.screen())),'roll LCD did not zoom');
      }
      tap('knob',0,1);
      assert.equal(synth.notes().span,1);
      tap('knob',3,1);
      assert.equal(synth.notes().span,1);
      if(since(8,3)){
        const edit=synth.notes();
        assert.equal(edit.playingStep,0);
        tap('button',10);
        let last=0,wrapped=false;
        for(let i=0;i<320;i++){
          synth.render(32);
          const pos=synth.notes();
          assert.equal(pos.step,edit.step,'playback moved the edit cursor');
          assert.equal(pos.span,1);
          assert(pos.playingStep>0&&pos.playingStep<=pos.total);
          if(pos.playingStep<last){wrapped=true;break;}
          last=pos.playingStep;
        }
        assert(wrapped&&last>=edit.total-1,'playhead did not loop');
        tap('button',10);
        assert.deepEqual(synth.notes(),edit,'STOP did not restore the editor');
        console.log(tag,'NOTES live playhead, loop and stop passed');
      }
      tap('knob',0,-4);
      assert.equal(synth.notes().span,16);
      tap('openSteps');
      assert.equal(synth.notes(),null);
      assert.equal(synth.steps().hits,start.hits,'zoom changed notes');
      console.log(tag,'NOTES piano roll zoom and return passed');
    }
    console.log(tag,'step sequencer, playhead and undo passed');
  }
  synth.e.rfm1_shutdown();
  console.log(tag,'display, demo, encoder and note passed');
}
