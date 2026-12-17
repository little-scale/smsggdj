const fs=require('node:fs'),cp=require('node:child_process'),assert=require('node:assert/strict');
function stats(file){
  const data=fs.readFileSync(file);
  const rms=[0,0],peak=[0,0];
  for(let i=44;i<data.length;i+=2){
    const v=data.readInt16LE(i),ch=(i/2)%2;
    rms[ch]+=v*v;peak[ch]=Math.max(peak[ch],Math.abs(v));
  }
  return {rms:rms.map(v=>+Math.sqrt(v*4/(data.length-44)).toFixed(2)),peak};
}
const take=fs.mkdtempSync('build/replay-');
for(const m of ['sms','gg','pal']){
  for(const song of ['ramp0','ramp1','ramp2','ramp3','kit0','tone','stereo','quiet','noise0','noise4','noise7','fmTone','fmDrums','fmPatch']){
    const base=m+'-'+song, wav=take+'/'+base+'.wav';
    const file='reference/'+base;
    const fm=song.startsWith('fm');
    cp.execFileSync('build/smdj-player',['--replay',file+'.csv','--fm',fm?'on':'off','--seconds','2','--rate','44100','--out',wav,...(m==='pal'?['--pal']:['--system',m])]);
    const a=stats(file+'.wav'),b=stats(wav);
    if(song.startsWith('ramp')){
      const c=Math.min(+song.at(-1),2);
      const values=fs.readFileSync(file+'.csv','utf8').trim().split('\n').slice(1,13).map(l=>+l.split(',')[3]);
      assert.deepEqual(values,[129+32*c,0,...[0,1,3,5,7,9,11,12,14,15].map(v=>144+32*c+v)]);
    }
    console.log(base,a.rms,b.rms);
    for(let c=0;c<2;c++) {
      if(song==='quiet') assert.equal(a.peak[c]+b.peak[c],0);
      else if(fm&&m==='gg')assert(a.peak[c]===0&&b.rms[c]>0);
      else assert(a.rms[c]>0 && b.rms[c]>0);
    }
  }
}
