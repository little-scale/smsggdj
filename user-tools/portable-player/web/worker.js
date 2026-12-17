// One worker per take. Termination cancels even a long preroll immediately.
let w, p, mix, taps, cursor, rate, outputs, endFrame=Infinity;
function setMix(d){
  w.smdj_set_mask(p,d.mask);
  for(let i=0;i<outputs;i++)w.smdj_set_gain(p,i,d.gains[i]);
}
function render(n, withStems=false) {
  if (w.smdj_render(p,n,mix,withStems?taps:0)) throw Error('Render failed');
  return new Int16Array(w.memory.buffer,mix,n*2);
}
function sendBlock(link) {
  const n=Math.min(1024,endFrame-cursor);
  if(!n)return;
  const a=render(n,true), pcm=new Float32Array(a.length);
  const st=new Int16Array(w.memory.buffer,taps,n*2*outputs);
  const peaks=Array(outputs).fill(0), lanes=Array.from({length:4},(_,c)=>w.smdj_position(p,c)>>>0);
  for(let i=0;i<a.length;i++) pcm[i]=a[i]/32768;
  for(let i=0;i<st.length;i++) peaks[(i>>1)%outputs]=Math.max(peaks[(i>>1)%outputs],Math.abs(st[i]));
  cursor+=n;
  link.postMessage({pcm,status:{lanes,peaks,time:cursor/rate,ended:cursor===endFrame}},[pcm.buffer]);
}
function wav(n) {
  const buffer=new ArrayBuffer(44+4*n), v=new DataView(buffer);
  for(const [i,s] of [[0,'RIFF'],[8,'WAVEfmt '],[36,'data']])
    for(let j=0;j<s.length;j++)v.setUint8(i+j,s.charCodeAt(j));
  for(const [i,x] of [[4,36+4*n],[16,16],[24,rate],[28,rate*4],[40,4*n]]) v.setUint32(i,x,true);
  for(const [i,x] of [[20,1],[22,2],[32,4],[34,16]]) v.setUint16(i,x,true);
  return new Int16Array(buffer,44);
}
function save(d,n) {
  const count=d.stems?outputs+1:1;
  if(!Number.isSafeInteger(n)||n<=0||count*(44+4*n)>128*1024*1024) throw Error('Shorten the take to fit 128 MiB.');
  const files=Array.from({length:count},()=>wav(n));
  for(let i=0;i<n;i+=8192){
    const size=Math.min(n-i,8192);
    files[0].set(render(size,d.stems),i*2);
    if(d.stems){
      const st=new Int16Array(w.memory.buffer,taps,size*2*outputs);
      for(let k=0;k<size*2;k++) for(let c=0;c<outputs;c++)
        files[1+c][i*2+k]=st[(k>>1)*2*outputs+2*c+(k&1)];
    }
    if(!(i%131072))postMessage({progress:i/n});
  }
  const buffers=files.map(f=>f.buffer);
  const zip=d.stems?wavZip(buffers,['Mix',...d.names]):null;
  postMessage({buffers,zip,seconds:n/rate},buffers);
}
onmessage=({data:d})=>{
  if(d.update){setMix(d);return;}
  try{
    w=new WebAssembly.Instance(d.module).exports;w._initialize();
    rate=d.rate;p=w.smdj_create(d.machine,d.video,rate);
    if(!p||w.smdj_set_fm(p,+d.fm))throw Error('Cannot initialise player');
    outputs=w.smdj_outputs(p);
    if(d.bank){
      const b=w.malloc(d.bank.length);
      new Uint8Array(w.memory.buffer,b,d.bank.length).set(d.bank);
      if(w.smdj_load_bank(p,b,d.bank.length))throw Error('Invalid sample bank');
      w.free(b);
    }
    mix=w.malloc(8192*4);taps=w.malloc(8192*outputs*4);
    const ptr=w.malloc(d.song.length);
    new Uint8Array(w.memory.buffer,ptr,d.song.length).set(d.song);
    if(!p||w.smdj_load_song(p,ptr,d.song.length)||w.smdj_start(p,d.row,d.seed)) throw Error('Invalid player settings');
    setMix(d);
    cursor=Math.round(d.seek*rate);
    let n=d.duration*rate;
    if(d.loops){
      const count=d.stems?outputs+1:1;
      const limit=d.link?3600*rate:Math.floor((128*1024*1024/count-44)/4);
      n=w.smdj_loop_frames(p,d.loops,limit,ptr);
      if(!n)throw Error('No complete loop within the limit. Try fewer loops or use seconds.');
      cursor=new DataView(w.memory.buffer).getUint32(ptr,true);
      endFrame=cursor+n;
    }
    for(let i=0;i<cursor;i+=8192)w.smdj_render(p,Math.min(8192,cursor-i),0,0);
    if(d.link)d.link.onmessage=()=>sendBlock(d.link);
    else save(d,n);
  }catch(error){ postMessage({error:error.message}); }
};
