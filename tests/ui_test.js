const fs=require('fs'),vm=require('vm'),assert=require('assert'),os=require('os'),path=require('path');
const outputDir=process.argv[2]||fs.mkdtempSync(path.join(os.tmpdir(),'sloop-ui-'));
let js=fs.readFileSync(__dirname+'/../source/ESP32_FM1/ui.h','utf8').split('<script>')[1].split('</script>')[0];
js=js.split("$('refresh').onclick")[0];
const ctx={console,Uint8Array,Float64Array,DataView,Math,ArrayBuffer,Error,Number,String,document:{}};
vm.createContext(ctx);vm.runInContext(js,ctx);
function wav(n,sr=44100){let a=new ArrayBuffer(44+2*n),v=new DataView(a),u=new Uint8Array(a);const t=(i,s)=>u.set(Buffer.from(s),i);t(0,'RIFF');v.setUint32(4,36+2*n,true);t(8,'WAVEfmt ');v.setUint32(16,16,true);v.setUint16(20,1,true);v.setUint16(22,1,true);v.setUint32(24,sr,true);v.setUint32(28,2*sr,true);v.setUint16(32,2,true);v.setUint16(34,16,true);t(36,'data');v.setUint32(40,2*n,true);for(let i=0;i<n;i++)v.setInt16(44+2*i,Math.sin(2*Math.PI*440*i/sr)*12000,true);return {name:'test.wav',arrayBuffer:async()=>a}}
(async()=>{let a=await ctx.fsmp([wav(44100)],'SINE',false,60,22050);assert(a.byteLength>11000&&a.byteLength<12000);fs.writeFileSync(path.join(outputDir,'sample-test.fsmp'),Buffer.from(a));
let kit=await ctx.fsmp([wav(4000),wav(5000),wav(6000)],'KIT',true,60,16000);assert(new Uint8Array(kit)[6]===3);fs.writeFileSync(path.join(outputDir,'kit-test.fsmp'),Buffer.from(kit));
await assert.rejects(ctx.fsmp([wav(441000)],'LONG',false,60,22050));console.log('PASS: WAV -> FSMP, multi-zone kit, rejected oversize')})().catch(e=>{console.error(e);process.exitCode=1}).finally(()=>{if(!process.argv[2])fs.rmSync(outputDir,{recursive:true,force:true})})
