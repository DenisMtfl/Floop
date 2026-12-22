// SPDX-License-Identifier: GPL-3.0-only
'use strict';
const $=id=>document.getElementById(id);
const display=document.querySelector('canvas').getContext('2d',{alpha:false});
const device=document.querySelector('.device'), select=$('version');
const pads=[], keys=[], held=new Map();
let worker, context, gain, next=0, pending=0, ready=false, muted=true, epoch=0;
let releases=[], watchdog;
function status(text,state='') {
  $('status').textContent=text;
  $('status').className=state;
}
function post(type,id,value) {
  if(!ready)return;
  if(type==='button'&&id===10&&value)$('listen').textContent='Play / Stop';
  worker.postMessage({type,id,value});
}
// Projects outlive the page: one flash image for each release, in IndexedDB.
// Private windows may refuse it. The synth then starts blank, as before.
const store={
  open(){return this.db??=new Promise((done,fail)=>{
    const req=indexedDB.open('floop',1);
    req.onupgradeneeded=()=>req.result.createObjectStore('flash');
    req.onsuccess=()=>done(req.result);
    req.onerror=()=>fail(req.error);
  });},
  async run(mode,work){
    const tx=(await this.open()).transaction('flash',mode), req=work(tx.objectStore('flash'));
    return new Promise((done,fail)=>{
      tx.oncomplete=()=>done(req.result);
      tx.onerror=tx.onabort=()=>fail(tx.error);
    });
  }
};
async function savedFlash(tag){
  try{return await store.run('readonly',s=>s.get(tag));}catch{return null;}
}
async function keepFlash(tag,flash){
  try{await store.run('readwrite',s=>s.put(flash,tag));}
  catch{status('Could not store the project in this browser.','error');}
}
$('forget').onclick=async()=>{
  if(!confirm('Delete every project saved in this browser? This cannot be undone.'))return;
  try{await store.run('readwrite',s=>s.clear());$('help').close();loadRelease();}
  catch{status('Could not delete the saved projects.','error');}
};

// The recorder takes the samples as rendered, before the page volume.
let take=null;
function wavFile(chunks){
  const bytes=chunks.reduce((n,c)=>n+c.byteLength,0), head=new DataView(new ArrayBuffer(44));
  const text=(at,s)=>{for(let i=0;i<4;i++)head.setUint8(at+i,s.charCodeAt(i));};
  text(0,'RIFF');head.setUint32(4,36+bytes,true);text(8,'WAVE');text(12,'fmt ');
  head.setUint32(16,16,true);head.setUint16(20,1,true);head.setUint16(22,2,true);
  head.setUint32(24,44100,true);head.setUint32(28,176400,true);
  head.setUint16(32,4,true);head.setUint16(34,16,true);text(36,'data');head.setUint32(40,bytes,true);
  return new Blob([head,...chunks],{type:'audio/wav'});
}
function record(on){
  $('wav').setAttribute('aria-pressed',String(on));
  if(on){take={chunks:[],frames:0,shown:-1};return;}
  const done=take;
  take=null;
  $('wav').textContent='Record WAV';
  if(!done?.frames)return;
  const link=document.createElement('a');
  link.href=URL.createObjectURL(wavFile(done.chunks));
  link.download='floop-'+new Date().toISOString().slice(0,19).replace(/[T:]/g,'-')+'.wav';
  link.click();
  setTimeout(()=>URL.revokeObjectURL(link.href),60000);
}
function capture(data){
  if(!take)return;
  take.chunks.push(data);
  take.frames+=data.length/2;
  const s=Math.floor(take.frames/44100);
  if(s!==take.shown){
    take.shown=s;
    $('wav').textContent='Stop '+Math.floor(s/60)+':'+String(s%60).padStart(2,'0');
  }
  if(s>=600)record(false);
}
$('wav').onclick=()=>{if(!take)audio(true);record(!take);};

function audioLabel() {
  $('sound').textContent=muted?'Enable audio':'Mute';
  $('sound').setAttribute('aria-pressed',String(!muted));
}
function audio(enable=true) {
  try {
    if(!context) {
      const Context=window.AudioContext||window.webkitAudioContext;
      context=new Context({latencyHint:'interactive'});
      gain=context.createGain();
      gain.gain.value=0;
      gain.connect(context.destination);
    }
    if(context.state!=='running') context.resume().catch(()=>status('Tap Enable audio to resume.','error'));
    muted=!enable;
    gain.gain.setTargetAtTime(muted?0:hot?.95:1.9,context.currentTime,.009);
    audioLabel();
  } catch { status('Audio unavailable. Try a current browser.','error'); }
}
function gesture() { if(!context||context.state!=='running') audio(!context||!muted); }
function togglePlay() {
  if(!ready)return;
  audio(true);
  post('button',10,1);
  post('button',10,0);
}
$('sound').onclick=()=>audio(muted);
$('listen').onclick=togglePlay;
$('guide').onclick=()=>$('help').showModal();
$('close').onclick=()=>$('help').close();

// Keep the original canvas and all held controls mounted during layout changes.
function zoomLCD(on){
  device.classList.toggle('zoomed',on);
  $('zoom').setAttribute('aria-pressed',String(on));
}
$('zoom').onclick=()=>zoomLCD(!device.classList.contains('zoomed'));
function finish(color){
  device.classList.toggle('graphite',color==='graphite');
  for(const name of ['orange','graphite'])$(name).setAttribute('aria-pressed',String(name===color));
}
for(const name of ['orange','graphite'])$(name).onclick=()=>{
  finish(name);
  try{localStorage.setItem('floop.finish',name);}catch{/* Storage is optional. */}
};
try{if(localStorage.getItem('floop.finish')==='graphite')finish('graphite');}catch{}

// Schedule short buffers at the native 44.1 kHz rate. The audio context
// resamples to the output device. Avoid queuing seconds of stale input.
let silentAt=0;
function pump(){
  if(!ready || document.hidden)return;
  const running=context?.state==='running';
  const now=running?context.currentTime:performance.now()/1000;
  if(!running && now<silentAt)return;
  if(running && next-now+pending*512/44100>.046)return;
  if(pending>=4)return;
  const batches=running?1:3;
  if(!running)silentAt=now+1536/44100;
  for(let i=0;i<batches;i++) {
    pending++;
    worker.postMessage({type:'render',blocks:4});
  }
}
setInterval(pump,7);
// The firmware leaves its DAC 6 dB of room. The page gives them back, unless a release goes above half scale.
let hot=false;
function schedule(data) {
  pending--;
  if(context?.state!=='running'||document.hidden)return;
  if(!hot&&data.some(x=>x>16900||x< -16900)){
    hot=true;
    if(!muted)gain.gain.setTargetAtTime(.95,context.currentTime,.002);
  }
  if(take)capture(hot?data:data.map(x=>x*1.9));
  const buffer=context.createBuffer(2,data.length/2,44100);
  for(let c=0;c<2;c++) {
    const out=buffer.getChannelData(c);
    for(let i=0;i<out.length;i++)out[i]=data[i*2+c]/32768;
  }
  const src=context.createBufferSource();
  src.buffer=buffer;
  src.connect(gain);
  next=Math.max(next,context.currentTime+.006);
  src.start(next);
  next+=buffer.duration;
}

function stop() {
  record(false);
  clearTimeout(watchdog);
  showSteps(null);
  showNotes(null);
  hasRoll=false;
  $('stepMode').hidden=true;
  clearInputs();
  ready=false;
  pending=next=0;
  worker?.terminate();
  worker=null;
  if(context) {
    context.close().catch(()=>{});
    context=gain=null;
  }
  muted=true;
  audioLabel();
  $('listen').textContent='▶  Play demo';
  drawLights(new Uint8Array(41));
  device.setAttribute('aria-busy','true');
  $('sound').disabled=$('listen').disabled=$('wav').disabled=true;
  display.clearRect(0,0,240,240);
}
function fail(message) {
  stop();
  status(message+' Choose another release or restart.','error');
}
// The page can carry its modules (scripts/build-local.py) or fetch them.
const local=window.FLOOP_LOCAL;
async function unpack(text){
  const packed=await (await fetch('data:application/octet-stream;base64,'+text)).blob();
  return new Response(packed.stream().pipeThrough(new DecompressionStream('gzip'))).arrayBuffer();
}
async function moduleBytes(item){
  if(item.data)return unpack(item.data);
  const res=await fetch('./modules/'+item.file,{signal:AbortSignal.timeout(30000)});
  if(!res.ok)throw Error('Release unavailable.');
  const bytes=await res.arrayBuffer();
  const digest=await crypto.subtle.digest('SHA-256',bytes);
  const hex=Array.from(new Uint8Array(digest),x=>x.toString(16).padStart(2,'0')).join('');
  if(hex!==item.sha256)throw Error('Firmware checksum failed.');
  return bytes;
}
const number=item=>item.tag.replace(/^v|-(BT-)?USB-.*/g,'');
let comparing=!!local, heard=0;
function older(){return releases[select.selectedIndex+1];}
function hear(i){
  heard=i;
  $('hearA').setAttribute('aria-pressed',String(!i));
  $('hearB').setAttribute('aria-pressed',String(!!i));
}
function choose(i){
  if(!ready||$('ab').hidden)return;
  hear(i);
  worker.postMessage({type:'select',id:i});
  status('You hear '+$(i?'hearB':'hearA').textContent+'. Press X to switch.','on');
}
$('hearA').onclick=()=>choose(0);
$('hearB').onclick=()=>choose(1);
$('compare').onclick=()=>{comparing=!comparing;loadRelease();};
async function loadRelease(){
  const item=releases[select.selectedIndex];
  if(!item)return;
  const seq=++epoch;
  stop();
  hot=false;
  $('restart').disabled=false;
  $('download').href='https://github.com/DenisMtfl/Floop/releases/tag/'+encodeURIComponent(item.tag);
  history.replaceState(null,'','#'+encodeURIComponent(item.tag));
  status('Loading '+item.tag+'…');
  try {
    const rival=comparing?older():null;
    const [bytes,other,flash]=await Promise.all([moduleBytes(item),rival&&moduleBytes(rival),savedFlash(item.tag)]);
    if(seq!==epoch)return;
    $('compare').hidden=!older();
    $('compare').setAttribute('aria-pressed',String(!!rival));
    $('ab').hidden=$('duelTip').hidden=!rival;
    if(rival){$('hearA').textContent=number(item);$('hearB').textContent=number(rival);}
    hear(0);
    worker=new Worker(local?URL.createObjectURL(new Blob([local.engine],{type:'text/javascript'})):'./engine.js?v=31715');
    worker.onerror=()=>{if(seq===epoch)fail('Could not start the emulator.');};
    worker.onmessage=({data})=>{
      if(seq!==epoch)return;
      if(data.type==='error')return fail(data.message);
      if(data.type==='ready') {
        clearTimeout(watchdog);
        ready=true;
        $('stepMode').hidden=!data.easy;
        hasRoll=data.notes;
        device.setAttribute('aria-busy','false');
        $('sound').disabled=$('listen').disabled=$('wav').disabled=false;
        master=Math.max(0,Math.min(1023,data.master));
        knobs[7].label(master);
        status('Ready · Play a key or start the demo.','on');
        pump();
      } else if(data.type==='screen'){
        display.putImageData(new ImageData(data.pixels,240,240),0,0);
        showSteps(data.steps);
        showNotes(data.notes);
        knobs[1].tempo(data.bpm);
        drawLights(data.lights);
      } else if(data.type==='audio')schedule(data.audio);
      else if(data.type==='flash')keepFlash(item.tag,data.flash);
    };
    watchdog=setTimeout(()=>fail('Startup timed out.'),10000);
    worker.postMessage({type:'load',bytes,other,flash},other?[bytes,other]:[bytes]);
  }catch(e){if(seq===epoch)fail(e.message);}
}
$('restart').onclick=loadRelease;

function hold(node,source){
  if(!ready||held.has(source)||node.disabled)return;
  if(node.dataset.kind==='button'&&node.dataset.id==='10')audio(true);
  else gesture();
  const id=Number(node.dataset.id);
  if(!node.classList.contains('down'))post(node.dataset.kind,id,1);
  held.set(source,node);
  node.classList.add('down');
}
function release(source) {
  const node=held.get(source);
  if(!node)return;
  held.delete(source);
  if(Array.from(held.values()).includes(node))return;
  node.classList.remove('down');
  post(node.dataset.kind,Number(node.dataset.id),0);
}
function clearInputs() {
  for(const src of [...held.keys()])release(src);
  post('clear');
}
window.addEventListener('blur',clearInputs);
document.addEventListener('visibilitychange',()=>{
  clearInputs();
  if(document.hidden&&context)audio(false);
  if(!document.hidden&&ready)pump();
});
function control(parent,kind,id,name,title) {
  const el=document.createElement('button');
  el.type='button';
  el.textContent=name;
  el.setAttribute('aria-label',title);
  el.className=kind==='button'?'pad':'key';
  el.dataset.kind=kind;
  el.dataset.id=id;
  el.onpointerdown=e=>{
    if(e.button!==0)return;
    e.preventDefault();
    el.setPointerCapture(e.pointerId);
    hold(el,e.pointerId);
  };
  if(kind==='note')el.onpointermove=e=>{
    if(!el.hasPointerCapture(e.pointerId)||grid?.tools)return;
    const key=document.elementFromPoint(e.clientX,e.clientY)?.closest('.key');
    if(held.get(e.pointerId)!==key){
      release(e.pointerId);
      if(key)hold(key,e.pointerId);
    }
  };
  el.onlostpointercapture=el.onpointerup=el.onpointercancel=e=>release(e.pointerId);
  el.onclick=e=>{if(e.detail===0&&!e.pointerType){hold(el,el);release(el);}};
  el.oncontextmenu=e=>e.preventDefault();
  $(parent).append(el);
  return el;
}
// Order on the faceplate differs from the RemoteFM1 button IDs.
const names=['FX','SEL','ENV','LFO','EDIT','GLO','HOME','SAVE','ARP','SEQ','PLAY','REC','OCT-','OCT+'];
for(const i of [12,13,0,1,2,3,4,5,6,7,8,9,10,11]){
  pads[i]=control(i>=12?'octaves':'modes','button',i,names[i],i===10?'Play / stop':i===11?'Record':names[i]);
}
const stopLabel=document.createElement('span');
stopLabel.textContent='STOP';
pads[10].append(stopLabel);
const upperLabels=['OP1','OP2','OP3','OP4','OP5','OP6','PIT','GLO','MONO','POLY',''];
const whiteKeys='ASDFGHJKL;', blackKeys='WERTYIO';
const shortcuts=new Map();
let whites=0,blacks=0;
for(let i=0;i<27;i++) {
  const midi=i+53, pitch=midi%12;
  const sharp=[1,3,6,8,10].includes(pitch);
  const letter=(sharp?blackKeys[blacks++]:whiteKeys[whites++])||'';
  const name=['C','C♯','D','D♯','E','F','F♯','G','G♯','A','A♯','B'][pitch]+(Math.floor(midi/12)-1);
  const el=control('keyboard','note',i,sharp?upperLabels[blacks-1]:'',name);
  el.dataset.note=name;
  el.title=el.dataset.hint=letter?name+' ('+letter+')':name;
  if(letter)el.setAttribute('aria-keyshortcuts',letter);
  el.style.gridColumn=(sharp?whites*2:whites*2-1)+' / span 2';
  if(sharp)el.classList.add('sharp');
  if(letter)shortcuts.set(letter,el);
  keys.push(el);
}
// Leave both rows of physical keys available in SEQ. The lower keys
// double as the 16 switches; the upper keys still select drum sounds.
const white=keys.filter(key=>!key.classList.contains('sharp'));
const panelLights=[...pads,...keys];
const previousLevels=new Uint8Array(41);
function drawLights(levels){
  if(!levels)return;
  levels.forEach((value,i)=>{
    if(value===previousLevels[i])return;
    previousLevels[i]=value;
    panelLights[i].classList.toggle('lit',value>=128);
    panelLights[i].classList.toggle('dim',value>0&&value<128);
  });
}
let grid=null,roll=null,hasRoll=false,pinch=0,wheel=0,wheelTime=0;
function showNotes(state){
  if(!state&&!roll)return;
  if(!!state!==!!roll){
    $('roll').hidden=!state;
    $('steps').hidden=!state&&!grid;
    display.canvas.classList.toggle('roll',!!state);
    pinch=wheel=0;
    if(state)status('Scroll or pinch the roll to zoom. Arrows select notes. Keys write notes.','on');
    else if(!grid&&!$('status').classList.contains('error'))status('Ready to play.','on');
  }
  const prev=roll;
  roll=state;
  if(state&&(state.playingStep!==prev?.playingStep||state.total!==prev?.total)){
    $('rollPlay').hidden=!state.playingStep;
    $('rollPlay').textContent=state.playingStep?'▶ '+state.playingStep+'/'+state.total:'';
  }
  if(!state||(prev?.step===state.step&&prev.span===state.span&&prev.total===state.total))return;
  $('rollPosition').textContent='Step '+state.step+'/'+state.total;
  $('rollSpan').textContent=state.span+(state.span===1?' step':' steps');
  $('rollIn').disabled=state.span<=1;
  $('rollOut').disabled=state.span>=state.total;
}
function zoomRoll(direction){
  if(!roll||held.size||(direction>0?roll.span<=1:roll.span>=roll.total))return;
  post('knob',0,direction);
}
$('rollIn').onclick=()=>zoomRoll(1);
$('rollOut').onclick=()=>zoomRoll(-1);
$('prevTone').onclick=()=>{if(roll&&!held.size)post('knob',3,-1);};
$('nextTone').onclick=()=>{if(roll&&!held.size)post('knob',3,1);};
display.canvas.addEventListener('wheel',e=>{
  if(!roll||held.size||!e.deltaY||e.ctrlKey||e.metaKey)return;
  e.preventDefault();
  if(e.timeStamp-wheelTime>180||wheel*e.deltaY<0)wheel=0;
  wheelTime=e.timeStamp;
  wheel+=e.deltaY*(e.deltaMode?40:1);
  if(Math.abs(wheel)>=36){zoomRoll(-Math.sign(wheel));wheel=0;}
},{passive:false});
function pinchRoll(e){
  if(!roll||e.touches.length!==2){pinch=0;return;}
  if(e.cancelable)e.preventDefault();
  const [a,b]=e.touches;
  const distance=Math.hypot(a.clientX-b.clientX,a.clientY-b.clientY);
  if(!pinch)pinch=distance;
  else if(distance>pinch*1.24||distance<pinch/1.24){
    zoomRoll(distance>pinch?1:-1);
    pinch=distance;
  }
}
for(const name of ['touchstart','touchmove','touchend','touchcancel'])
  display.canvas.addEventListener(name,pinchRoll,{passive:false});
const actions=['S1','S2','S3','S4','D1','D2','Mute','Solo','Left','Right','Flip','Back','Half','×2','Undo','Redo'];
const trackButtons=actions.slice(0,6).map((label,i)=>{
  const button=document.createElement('button');
  button.textContent=label;
  button.title=(i<4?'Synth ':'Drums ')+(i<4?i+1:i-3);
  button.setAttribute('aria-label','Track '+(i+1)+' · '+button.title);
  button.onclick=()=>{if(grid&&!held.size)post('track',1,i+1-grid.track);};
  $('tracks').append(button);
  return button;
});
function tapPanel(id){
  if(!grid||held.size)return;
  hold(pads[id],pads[id]);release(pads[id]);
}
$('tools').onclick=()=>tapPanel(4);
$('openNotes').onclick=()=>tapPanel(9);
$('earlier').onclick=()=>tapPanel(12);
$('later').onclick=()=>tapPanel(13);
$('zoomIn').onclick=()=>post('knob',0,1);
$('zoomOut').onclick=()=>post('knob',0,-1);
function tapStep(i){
  if(!grid||i<0||i>=grid.count)return;
  hold(white[i],white[i]);
  release(white[i]);
}
function showSteps(state){
  if(!state&&!grid)return;
  if(!!state!==!!grid){
    if(!$('status').classList.contains('error')){
      status(state?'Tap steps to edit. Use + or - to change the note or pad.':'Ready to play.','on');
    }
    $('keyboard').classList.toggle('sequencing',!!state);
    if(!state)for(const button of white){
      button.title=button.dataset.hint;
      button.removeAttribute('aria-pressed');
      button.setAttribute('aria-label',button.dataset.note);
      button.textContent='';
      button.classList.remove('current','outside','action');
      button.disabled=false;
    }
    $('stepGrid').hidden=!state;
    $('steps').hidden=!state&&!roll;
    $('stepMode').textContent=state?'Back to keys':'Step sequencer';
    pads[9].classList.toggle('selected',!!state);
    display.canvas.classList.toggle('editable',!!state);
  }
  const prev=grid;
  grid=state;
  if(!state)return;
  if(state.track!==prev?.track){
    trackButtons.forEach((b,i)=>b.setAttribute('aria-pressed',String(i+1===state.track)));
    $('pitch').textContent=state.drum?'Pad':'Note';
  }
  if(prev&&prev.tools===state.tools&&prev.track===state.track&&prev.first===state.first&&
     prev.span===state.span&&prev.offset===state.offset&&prev.total===state.total&&prev.count===state.count&&
     prev.hits===state.hits&&prev.cursor===state.cursor)return;
  $('tools').hidden=!state.hasTools;
  $('openNotes').hidden=!hasRoll||state.tools||state.drum;
  $('tools').textContent=state.tools?'Steps':'Tools';
  $('stepZoom').hidden=!state.total||state.tools;
  $('span').textContent=state.span+(state.span===1?' step':' steps');
  $('zoomIn').disabled=state.span===1;
  $('zoomOut').disabled=state.span===16;
  $('earlier').disabled=state.first+state.offset===0;
  $('later').disabled=state.first+state.offset+state.span>=state.total;
  if(prev?.tools!==state.tools){
    status(state.tools?'Tap a tool on the display. Flip reverses the pattern.':
      'Tap a step to toggle it.'+(state.total?' Use SELECT to zoom.':''),'on');
  }
  white.forEach((button,i)=>{
    const step=state.first+i+1;
    button.disabled=i>=state.count;
    button.textContent=button.disabled?'':state.tools?actions[i]:String(step);
    button.title=state.tools?actions[i]:'Step '+step;
    button.setAttribute('aria-label',button.title);
    if(state.tools&&i>=8)button.removeAttribute('aria-pressed');
    else button.setAttribute('aria-pressed',String(!!(state.hits&(1<<i))));
    button.classList.toggle('action',state.tools);
    button.classList.toggle('outside',!state.tools&&(i<state.offset||i>=state.offset+state.span));
    button.classList.toggle('current',state.cursor===i);
  });
}
$('stepMode').onclick=()=>{
  if(held.size)return;
  if(!grid){gesture();post('openSteps');}
  else {hold(pads[6],pads[6]);release(pads[6]);}
};
$('undoStep').onclick=()=>{
  if(!grid||held.size)return;
  for(const id of [4,12]){post('button',id,1);post('button',id,0);}
};
$('lower').onclick=()=>post('knob',3,-1);
$('higher').onclick=()=>post('knob',3,1);
display.canvas.onclick=e=>{
  if(!grid)return;
  const r=display.canvas.getBoundingClientRect();
  const x=(e.clientX-r.left)*240/r.width;
  const y=(e.clientY-r.top)*240/r.height-40;
  const cols=grid.span>=8?4:grid.span>=2?2:1;
  if(y>=0&&y<144&&x>=0&&x<240){
    const row=Math.floor(y*(grid.span/cols)/144);
    tapStep(grid.offset+row*cols+Math.floor(x*cols/240));
  }
};
document.addEventListener('keydown',e=>{
  if(e.key==='Escape'&&!$('help').open)zoomLCD(false);
  if(e.ctrlKey||e.altKey||e.metaKey||$('help').open||e.target===select)return;
  // Space always controls transport. Enter activates a focused step.
  if(e.key.toUpperCase()==='X'&&!e.repeat&&!$('ab').hidden){e.preventDefault();return choose(1-heard);}
  const key=shortcuts.get(e.key.toUpperCase());
  if(e.code==='Space'||key) {
    e.preventDefault();
    if(e.repeat)return;
    if(key)hold(key,e.code);else togglePlay();
  }
});
document.addEventListener('keyup',e=>release(e.code));
let master=600;
const knobs=[];
for(const [id,title] of [[7,'MASTER'],[0,'SELECT'],[2,'PRESETS'],[1,'ALGORITHM'],[3,'K1'],[4,'K2'],[5,'K3'],[6,'K4']]){
  const label=document.createElement('label');
  label.textContent=title.startsWith('K')?'KNOB'+title.slice(1):title;
  const el=document.createElement('button');
  el.className='dial';
  el.setAttribute('aria-label',title);
  el.title=title+' · Drag vertically or use arrow keys';
  el.append(document.createElement('b'));
  label.append(el);
  $(id>=3&&id<=6?'params':'primary').append(label);
  let angle=0, y=0, moved=false;
  const draw=v=>el.style.setProperty('--turn',(id===7?v*270/1023-135:angle)+'deg');
  knobs[id]={label:draw,tempo(bpm){
    const text=bpm?'BPM '+bpm:title;
    if(label.firstChild.nodeValue===text)return;
    label.firstChild.nodeValue=text;
    el.setAttribute('aria-label',bpm?'BPM':title);
    el.title=text+' · Drag vertically or use arrow keys';
  }};
  const turn=steps=>{
    if(!ready||!steps)return;
    gesture();
    if(id===7){
      master=Math.max(0,Math.min(1023,master+steps*16));
      post('master',id,master);
    }else{
      angle+=steps*9;
      post('knob',id,steps);
    }
    draw(master);
  };
  el.onwheel=e=>{e.preventDefault();turn(-Math.sign(e.deltaY));};
  el.onpointerdown=e=>{el.setPointerCapture(e.pointerId);y=e.clientY;moved=false;};
  el.onpointermove=e=>{
    if(!el.hasPointerCapture(e.pointerId))return;
    const steps=Math.trunc((y-e.clientY)/5);
    if(steps){turn(steps);moved=true;y-=steps*5;}
  };
  el.onkeydown=e=>{
    if(['ArrowRight','ArrowUp','ArrowLeft','ArrowDown'].includes(e.key)){
      e.preventDefault();turn(['ArrowRight','ArrowUp'].includes(e.key)?1:-1);
    }
  };
  el.onclick=e=>{if(!moved||e.detail===0)turn(e.shiftKey?-1:1);};
}
// Refresh the menu without replacing the running synth or its unsaved pattern.
let catalogBusy=false;
async function refreshCatalog(){
  if(catalogBusy || document.hidden)return;
  catalogBusy=true;
  try {
    let items=window.FLOOP_LOCAL?.releases;
    if(!items){
      const response=await fetch('./releases.json',{cache:'no-store',signal:AbortSignal.timeout(15000)});
      if(!response.ok)throw Error('Release catalog unavailable');
      items=await response.json();
    }
    if(!Array.isArray(items)||!items.length||items.some(x=>!x||typeof x.tag!=='string'||
      typeof x.file!=='string'||!x.file.endsWith('.rfm1')||!/^[a-f0-9]{64}$/.test(x.sha256)))
      throw Error('Invalid release catalog');
    const initial=!releases.length;
    const requested=initial?location.hash.slice(1):select.value;
    // Keep an active version available even if it just left the public catalog.
    if(!initial && !items.some(x=>x.tag===requested)){
      const current=releases.find(x=>x.tag===requested);
      if(current)items.push(current);
    }
    if(items.length===releases.length && items.every((x,i)=>x.tag===releases[i].tag &&
      x.sha256===releases[i].sha256 && x.file===releases[i].file))return;
    select.replaceChildren(...items.map(x=>new Option(x.tag.replace(/-(BT-)?USB-.*/,''),x.tag)));
    releases=items;
    if(items.some(x=>x.tag===requested))select.value=requested;
    if(initial){
      select.disabled=false;
      select.onchange=()=>{select.blur();loadRelease();};
      loadRelease();
    }
  } catch {
    if(!releases.length)status('Cannot load releases. Reload the page or open Release files.','error');
  } finally { catalogBusy=false; }
}
document.addEventListener('visibilitychange',refreshCatalog);
window.setInterval(refreshCatalog,120000);
refreshCatalog();
