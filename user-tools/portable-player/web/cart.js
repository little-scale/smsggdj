// Check raw SRAM geometry and RLE boundaries before calling the shared
// Save Tool decoder. Broken slots should not hide valid neighbouring songs.
function cartSongs(bytes){
  if(![8192,16384,32768].includes(bytes.length)||!bytes.subarray(0,7).every((v,i)=>v===[83,77,68,74,52,1,32][i]))
    throw Error('Expected an 8, 16 or 32 KiB SMDJ4 save. Convert older saves with the Save Tool.');
  const safe=bytes.slice(),word=i=>bytes[i]+256*bytes[i+1];
  const invalid=[];
  for(let i=0;i<32;i++){
    const entry=32+32*i;
    if(bytes[entry]!==165)continue;
    const start=SMDJ4.HEAP_OFF+word(entry+2),end=start+word(entry+4);
    let ok=end>start&&end<=bytes.length&&end<= (start<16384?SMDJ4.cfgOff(bytes.length):32768);
    if(bytes[entry+1]===0){
      let count=0,j=start;
      while(ok&&j<end&&count<6912){
        const c=bytes[j++],n=4*((c&127)+(c&128?2:1));
        j+=c&128?4:n;count+=n;
      }
      ok=ok&&j===end&&count===6912;
    }else ok=ok&&bytes[entry+1]===1&&end-start===6912;
    if(!ok){safe[entry]=0;invalid.push(i);}
  }
  const songs=[];
  SMDJ4.readSav(safe).forEach((s,i)=>{
    if(!s)return;
    if(!s.checksumOK){invalid.push(i);return;}
    const song=SMDJ4.wrapSmdj4(s.block,s.echo);
    const name=String.fromCharCode(...s.name).split('\0')[0].replace(/[^ -~]/g,'').trim();
    songs.push({i,name,song});
  });
  return {songs,invalid};
}
async function readInput(file){
  if(file.size>65536)throw Error('Choose a .smdj4 song or an 8–32 KiB SMDJ4 cart save.');
  const data=new Uint8Array(await file.arrayBuffer());
  if(data[0]!==31||data[1]!==139)return data;
  const reader=file.stream().pipeThrough(new DecompressionStream('gzip')).getReader();
  const out=new Uint8Array(32768);
  let size=0;
  try{
    while(true){
      const {done,value}=await reader.read();
      if(done)return out.subarray(0,size);
      if(size+value.length>out.length)throw Error('Expanded save exceeds 32 KiB.');
      out.set(value,size);size+=value.length;
    }
  }finally{reader.cancel().catch(()=>{});}
}
