// Run from player root, with the observer build in argv[2]. Captures start at
// the same controller edge for every fixture, not the first audible sample.
const fs=require('node:fs'), {spawnSync}=require('node:child_process');
const assert=require('node:assert/strict'), crypto=require('node:crypto');
const dir=process.argv[2];
fs.mkdirSync('reference',{recursive:true});
for(const machine of ['sms','pal','gg']){
  const ext=machine==='pal'?'sms':machine;
  const rom=dir+'/tracker/build/smsggdj.'+ext;
  const stock=fs.readFileSync(rom);
  const hash=b=>crypto.createHash('sha256').update(b).digest('hex');
  assert.equal(hash(stock),ext==='gg'?'f4c8f53eda77f4c2c89a96c48db6f460d167e4c1c2218db52924db36ffd8f71e':'a1fb6db45655afaf498b184efb046e91e84e8971084b57c657c9884e69068977');
  const ramp=Buffer.from(stock), offset=ramp.readUInt16LE(0x8009);
  assert.equal(ramp[0x8008],2);
  for(let j=0;j<ramp.readUInt16LE(0x800b);j++) ramp[offset+j]=[0x01,0x35,0x79,0xbc,0xef][j%5];
  const modified='build/ramp.'+ext;
  fs.writeFileSync(modified,ramp);
  for(const name of require('./cases.js').filter(n=>!process.argv[3]||n.startsWith(process.argv[3]))){
    const isRamp=/^(ramp|speed)/.test(name), base='build/'+name.replace('ramp','kit');
    const prefix='reference/'+machine+'-'+name;
    const seconds=['four','external'].includes(name)?30:2;
    const result=spawnSync(dir+'/oracle',[isRamp?modified:rom,base+'.sav',base+'.smdj4',machine==='pal'?1:0,seconds*60+4,name.startsWith('fm')?1:0],
      {env:{...process.env,DYLD_LIBRARY_PATH:dir},maxBuffer:16000000});
    const log=result.stderr.toString();
    assert.equal(result.status,0,log.slice(-600));
    const frames=seconds*44100;
    assert(result.stdout.length>=4*frames);
    const header=Buffer.from('524946460000000057415645666d7420100000000100020044ac000010b10200040010006461746100000000','hex');
    header.writeUInt32LE(frames*4+36,4);header.writeUInt32LE(frames*4,40);
    fs.writeFileSync(prefix+'.wav',Buffer.concat([header,result.stdout.subarray(0,frames*4)]));
    let f=-1,seq=0;
    const csv=['frame,master,port,value,line,tstate,seq'];
    const frameClocks=3420*(machine==='pal'?313:262);
    const hz=machine==='pal'?53203424:53693175;
    for(const line of log.split('\n')){
      if(line.startsWith('frame ')) f=Number(line.slice(6))-310;
      if(!line.startsWith('io ')||f<0) continue;
      const [,sys,m,p,d]=line.split(' ');
      assert.equal(sys,ext==='gg'?'gg':'ms');
      const clock=f*frameClocks+Number(m);
      if(clock>=seconds*hz) continue;
      csv.push([f,clock,p,d,Math.floor(m/3420),Math.floor(m/15),seq++].join(','));
    }
    fs.writeFileSync(prefix+'.csv',csv.join('\n')+'\n');
    fs.writeFileSync(prefix+'.log',hash(isRamp?ramp:stock)+'\n'+log);
    console.log(prefix,seq,csv[1]||'silent');
  }
}
