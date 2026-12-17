const fs=require('node:fs'),cp=require('node:child_process'),assert=require('node:assert/strict');
const w=new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync('build/player.wasm'))).exports;
w._initialize();
const heap=new Uint8Array(w.memory.buffer),input=w.malloc(6928),mix=w.malloc(8192*4),stems=w.malloc(8192*52);
const dir=fs.mkdtempSync('build/parity-');
for(const [machine,rate,name] of [[0,48000,'four'],[1,44100,'four'],[2,96000,'stereo'],[2,48000,'echo'],[0,44100,'quiet'],[0,48000,'kit0'],[2,48000,'wave'],[0,48000,'fmAll'],[1,44100,'fmPatch'],[2,96000,'fmPitch']]){
  const file='build/'+name+'.smdj4', out=dir+'/'+machine+name;
  const fm=name.startsWith('fm'),mask=fm?8189:13;
  const outputs=['T1','T2','T3','NO','F1','F2','F3','F4','BD','SD','TT','TC','HH'].slice(0,fm?13:4);
  const args=['--out',out+'.wav','--stems',out,'--rate',rate,'--seconds',2,'--start',0.25,'--mask',mask,'--fm',fm?'on':'off',...(machine===1?['--pal']:['--system',machine?'gg':'sms']),file];
  cp.execFileSync('build/smdj-player',args);
  const p=w.smdj_create(machine,0,rate);
  assert.equal(w.smdj_set_fm(p,+fm),0);
  assert.equal(w.smdj_outputs(p),outputs.length);
  heap.set(fs.readFileSync(file),input);
  assert.equal(w.smdj_load_song(p,input,6928),0);
  for(const block of [37,512,8192]){
    w.smdj_start(p,0,1);w.smdj_set_mask(p,mask);
    const files=[out+'.wav',...outputs.map(n=>out+'/'+n+'.wav')].map(f=>fs.readFileSync(f));
    if(name==='fmAll')files.slice(1).forEach((f,i)=>assert(f.subarray(44).some(Boolean),outputs[i]+' silent'));
    for(let i=0;i<rate/4;i+=block)assert.equal(w.smdj_render(p,Math.min(rate/4-i,block),0,0),0);
    for(let i=0;i<2*rate;i+=block){
      const n=Math.min(2*rate-i,block);
      assert.equal(w.smdj_render(p,n,mix,stems),0);
      const view=new Int16Array(w.memory.buffer,stems,n*2*outputs.length);
      for(let j=0;j<n*2;j++){
        const offset=44+i*4+j*2;
        let sum=0;
        for(let c=0;c<outputs.length;c++){
          const sample=view[(j>>1)*2*outputs.length+c*2+(j&1)];
          assert.equal(sample,files[c+1].readInt16LE(offset));
          if(mask&(1<<c))sum+=sample;
        }
        sum=Math.max(-32768,Math.min(32767,sum));
        assert.equal(sum,files[0].readInt16LE(offset));
        assert.equal(sum,new DataView(w.memory.buffer).getInt16(mix+2*j,true));
      }
    }
  }
  w.smdj_destroy(p);
  console.log('native/Wasm mix, mask, seek, restart and all stems: OK',machine,rate,name);
}
