// SPDX-License-Identifier: GPL-3.0-only
// Floop browser host for the RemoteFM1 WebAssembly ABI. Also used by the
// Node smoke test. Each instance owns its virtual flash for one session.
'use strict';
class Instrument {
  constructor(bytes) {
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
    e.rfm1_flash_stage(0,0);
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
    if (type==='master') {
      m.setInt32(p[6],Math.max(0,Math.min(1023,value)),true);
    } else if (type==='knob') {
      const addr=p[5]+4*m.getUint8(p[14]+id);
      m.setInt32(addr,m.getInt32(addr,true)+value*m.getInt8(p[15]+id),true);
    } else if (type==='clear') {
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

if (typeof module!=='undefined') module.exports=Instrument;
else {
  let synth, last=-1;
  self.onmessage=({data})=>{
    try {
      if(data.type==='load') {
        synth=new Instrument(data.bytes);
        // Let the input matrix settle before the first user gesture.
        synth.render(90);
        self.postMessage({type:'ready',master:synth.mem.getInt32(synth.p[6],true)});
      } else if(data.type==='render') {
        const audio=synth.render(data.blocks);
        self.postMessage({type:'audio',audio},[audio.buffer]);
      } else {
        synth.input(data.type,data.id,data.value);
        return;
      }
      if(synth.ms-last>=30) {
        last=synth.ms;
        const pixels=synth.screen();
        self.postMessage({type:'screen',pixels,led:synth.mem.getUint8(synth.p[10])},[pixels.buffer]);
      }
    } catch (error) { self.postMessage({type:'error',message:error.message}); }
  };
}
