// SPDX-License-Identifier: GPL-3.0-only
// Floop browser host for the RemoteFM1 WebAssembly ABI. Also used by the
// Node smoke test. Each instance owns its virtual flash for one session.
'use strict';
const ledIndex=[
  3,7,24,16,8,0,37,33,28,20,12,4,41,29,
  15,11,23,19,31,27,35,39,43,2,6,10,14,18,22,26,30,34,38,42,1,5,9,13,17,25,21
];
const FLASH_BYTES=1<<20;
class Instrument {
  constructor(bytes, flash) {
    const wasi = {proc_exit() { throw Error('Firmware stopped'); },
      fd_write: () => 8, fd_read: () => 8, fd_close: () => 8, fd_seek: () => 8};
    const e = this.e = new WebAssembly.Instance(new WebAssembly.Module(bytes),
      {wasi_snapshot_preview1: wasi}).exports;
    e._initialize();
    const desc = e.rfm1_get(6);
    if (!desc || e.rfm1_version() !== 1) throw Error('Unsupported RemoteFM1 version');
    const mem = this.mem = new DataView(e.memory.buffer);
    const layout = e.rfm1_layout;
    const panel = mem.getUint32(desc + layout(30), true);
    this.p = Array.from({length:17}, (_,i) => panel + layout(i));
    const text = e.rfm1_alloc(8192);
    if (!panel || !text || layout(12)-layout(11) < 240*240*2) throw Error('Invalid panel');
    this.out = new Int16Array(e.memory.buffer, text + 1024, 256);
    // A flash image from an earlier session, or a blank one.
    const at=flash?.length===FLASH_BYTES ? e.rfm1_alloc(FLASH_BYTES) : 0;
    if(at)new Uint8Array(e.memory.buffer,at,FLASH_BYTES).set(flash);
    e.rfm1_flash_stage(at,at?FLASH_BYTES:0);
    if(at)e.rfm1_free(at);
    const path = 'fm1core:staged';
    for (let i=0; i<=path.length; i++) mem.setUint8(text+i, path.charCodeAt(i) || 0);
    e.rfm1_options(text,0,0,1);
    e.rfm1_boot_options(-1,0,-1);
    mem.setUint8(this.p[16],2);
    e.rfm1_init(0);
    this.ms=0;
    this.frames=0;
    this.release=new Map();
    this.lcd = new Uint8Array(e.memory.buffer,this.p[11],240*240*2);
  }

  input(type,id,value) {
    const {mem:m,p}=this;
    if(type==='openSteps' && this.e.floop_steps) {
      // Start from Home even if SEQ was last on the advanced editor.
      this.input('button',6,1);
      this.input('button',6,0);
      this.seqAt=this.ms+60;
    } else if(type==='track'){
      if(this.e.floop_track)this.e.floop_track(value);
      else this.input('knob',1,value);
    } else if (type==='master') {
      m.setInt32(p[6],Math.max(0,Math.min(1023,value)),true);
    } else if (type==='knob') {
      const addr=p[5]+4*m.getUint8(p[14]+id);
      m.setInt32(addr,m.getInt32(addr,true)+value*m.getInt8(p[15]+id),true);
    } else if (type==='clear') {
      this.seqAt=null;
      this.release.clear();
      for (let i=1;i<=4;i++) m.setUint32(p[i],0,true);
    } else if (type==='note'||type==='button') {
      const key=type==='note', addr=p[key?1:2], tap=p[key?3:4];
      const mask=1<<(key?id:m.getUint8(p[13]+id));
      const tag=type+id;
      if (value) {
        this.release.delete(tag);
        if (key) m.setUint8(p[7]+id,100);
        m.setUint32(addr,m.getUint32(addr,true)|mask,true);
        m.setUint32(tap,m.getUint32(tap,true)|mask,true);
      } else {
        // Preserve taps shorter than a UI frame, including keyboard clicks.
        this.release.set(tag,{addr,mask,at:this.ms+24});
      }
    }
  }

  render(blocks) {
    const samples=new Int16Array(256*blocks);
    const {e,mem}=this;
    for (let i=0;i<blocks;i++) {
      const target=Math.ceil((this.frames+128)*1000/44100);
      while (this.ms<=target) {
        for (const [tag,r] of this.release) if (this.ms>=r.at) {
          mem.setUint32(r.addr,mem.getUint32(r.addr,true)&~r.mask,true);
          this.release.delete(tag);
        }
        if(this.seqAt!=null && this.ms>=this.seqAt){
          this.seqAt=null;
          this.input('button',9,1);
          this.input('button',9,0);
        }
        e.rfm1_tick(this.ms);
        if (this.ms%15===0) e.rfm1_frame();
        else e.rfm1_idle();
        this.ms++;
      }
      e.rfm1_audio(this.out.byteOffset,128);
      samples.set(this.out,i*256);
      this.frames+=128;
    }
    if (e.rfm1_halted()) throw Error('Firmware halted. Restart to try again.');
    return samples;
  }

  // Optional read-only snapshot provided by Floop 3.7+. The firmware
  // remains the only sequencer, including for edits during playback.
  notes() {
    const n=this.e.floop_notes?.();
    return n?{span:n&255,total:(n>>>8)&255,step:1+((n>>>16)&255),playingStep:n>>>24}:null;
  }

  steps() {
    const read=this.e.floop_steps;
    const state=read?.(0);
    if(!state)return null;
    const details=read(1);
    return {hits:state&65535, count:(state>>>16)&31, cursor:((state>>>21)&31)-1,
      first:(details&15)*16, track:1+((details>>>4)&15), drum:!!(details&256),
      hasTools:!!(details&512), tools:!!(details&1024),
      span:(details>>>11)&31 || 16, offset:(details>>>16)&15, total:(details>>>20)&255};
  }

  // FM-1 PANEL_MAP (hal/fm1/fm1.h), PA5..PA8. The RemoteFM1 panel
  // stores the four LED levels of each column in consecutive bytes.
  // Projects saved with SAVE live in the virtual flash.
  flash() {
    const at=this.e.rfm1_flash();
    return at?new Uint8Array(this.e.memory.buffer,at,FLASH_BYTES).slice():null;
  }

  lights() {
    const {mem,p}=this;
    const lights=new Uint8Array(41);
    if(p[10]-p[9]!==44)return lights;
    for(let i=0;i<14;i++)lights[i]=mem.getUint8(p[9]+ledIndex[mem.getUint8(p[13]+i)]);
    for(let k=14;k<41;k++)lights[k]=mem.getUint8(p[9]+ledIndex[k]);
    lights[10]=Math.max(lights[10],mem.getUint8(p[10]));
    return lights;
  }

  screen() {
    const pixels=new Uint8ClampedArray(240*240*4);
    for(let i=0,k=0;i<this.lcd.length;i+=2) {
      const v=(this.lcd[i]<<8)|this.lcd[i+1];
      pixels[k++]=Math.round((v>>11)*255/31);
      pixels[k++]=Math.round(((v>>5)&63)*255/63);
      pixels[k++]=Math.round((v&31)*255/31);
      pixels[k++]=255;
    }
    return pixels;
  }
}

// Two releases side by side. Both get every input and render every block, so
// switching changes the sound and nothing else. A short fade hides the seam.
class Pair {
  constructor(list){this.list=list;this.at=0;this.from=0;}
  get active(){return this.list[this.at];}
  select(i){if(i!==this.at&&this.list[i]){this.from=this.at;this.at=i;}}
  input(...args){for(const synth of this.list)synth.input(...args);}
  render(blocks){
    const all=this.list.map(synth=>synth.render(blocks));
    const out=all[this.at], old=all[this.from];
    if(this.from!==this.at){
      const n=out.length/2;
      for(let i=0;i<n;i++){
        const g=(i+1)/n;
        for(let c=0;c<2;c++)out[2*i+c]=Math.round(old[2*i+c]+(out[2*i+c]-old[2*i+c])*g);
      }
      this.from=this.at;
    }
    return out;
  }
}

if (typeof module!=='undefined') { module.exports=Instrument; Instrument.Pair=Pair; }
else {
  let pair, last=-1, dirty=0, changed=0;
  // Report a changed flash once it has been quiet for half a second, so a
  // save in progress is never stored halfway.
  function keepFlash(synth){
    const now=synth.e.rfm1_flash_dirty();
    if(now!==dirty){dirty=now;changed=synth.ms;}
    if(changed&&synth.ms-changed>500){
      changed=0;
      const flash=synth.flash();
      if(flash)self.postMessage({type:'flash',flash},[flash.buffer]);
    }
  }
  self.onmessage=({data})=>{
    try {
      if(data.type==='load') {
        pair=new Pair([data.bytes,data.other].filter(Boolean).map(bytes=>new Instrument(bytes,data.flash)));
        // Let the input matrix settle before the first user gesture.
        pair.render(90);
        const synth=pair.active;
        dirty=synth.e.rfm1_flash_dirty();
        self.postMessage({type:'ready',easy:!!synth.e.floop_steps,notes:!!synth.e.floop_notes,master:synth.mem.getInt32(synth.p[6],true)});
      } else if(data.type==='render') {
        const audio=pair.render(data.blocks);
        self.postMessage({type:'audio',audio},[audio.buffer]);
        keepFlash(pair.list[0]);
      } else if(data.type==='select') {
        pair.select(data.id);
        last=-1;
      } else {
        pair.input(data.type,data.id,data.value);
        return;
      }
      const synth=pair.active;
      if(synth.ms-last>=30) {
        last=synth.ms;
        const pixels=synth.screen();
        self.postMessage({type:'screen',pixels,bpm:synth.e.floop_bpm?.(),steps:synth.steps(),notes:synth.notes(),lights:synth.lights()},[pixels.buffer]);
      }
    } catch (error) { self.postMessage({type:'error',message:error.message}); }
  };
}
