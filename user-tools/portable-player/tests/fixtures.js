// Generate songs through the actual v0.48 exporter. No existing saves involved.
const S = require('../../../tools/smdj4.js');
const fs = require('node:fs'), assert = require('node:assert/strict');
fs.mkdirSync('build', {recursive:true});
function save(name, block, echo = Uint8Array.of(0,2,4,4,8,0,0,0)) {
  const w = S.wrapSmdj4(block, echo);
  const sav = S.buildSav([{block, echo, name:Buffer.from('TEST    ')}],16);
  const back = S.readSav(sav)[0];
  assert(back.checksumOK);
  assert.deepEqual(back.block,w.slice(16));
  assert.deepEqual(back.echo,w.slice(7,15));
  fs.writeFileSync('build/'+name+'.smdj4',w);
  fs.writeFileSync('build/'+name+'.sav',sav);
  return w;
}
const b = new Uint8Array(6912);
b.fill(255,0xe00,0x1500);
b.fill(6,0x1a00);
b[0x1300]=b[0xe00]=b[0xe01]=0;
b[256]=25; b[0x1501]=10; b[0x1503]=3; b[0x1509]=255;
assert.equal(Buffer.from(save('sentinel',b,Uint8Array.of(1,3,6,2,4,1,254,7))).readUInt16LE(5),0xfd28);
function blank() {
  const a = new Uint8Array(6912);
  a.fill(255,0xe00,0x1500);
  for(let i=257;i<0xe00;i+=4) a[i]=255;
  for(let i=0x1600;i<0x1a00;i+=4) a[i]=255;
  for(let i=0;i<16;i++) a.set([0,15,3,1,0,0,0,0,0,255,1],0x1500+16*i);
  a.set([6,6],0x1a00);
  return a;
}
function chain(a,c,n=c,row=0) {
  a[0x1300+4*row+c]=n;
  a.set([n,0],0xe00+n*32);
}
function note(a,p,r,n,i,cmd=0,arg=0) {
  a.set([n,i,cmd,arg],256+64*p+4*r);
}
const a=blank();
save('quiet',a);
chain(a,0); note(a,0,0,25,0);
a.set([0,10,0,3],0x1500);
save('tone',a);
save('echo',a,Uint8Array.of(2,2,4,2,4,1,0,7));
note(a,0,0,25,0,17,16); note(a,0,8,25,0,17,1);
save('stereo',a);
for(let c=0;c<4;c++){
  const d=blank(); chain(d,c); note(d,c,0,1,0); d.set([2,15,0],0x1500);
  save('kit'+c,d);
  if(c) {
    note(d,c,0,1,0,19,c);
    save('speed'+c,d);
  }
}
const wave=blank();
chain(wave,2);note(wave,2,0,13,0);
wave.set([3,15,0,3,0],0x1500);
for(let i=0;i<32;i++)wave[i]=i<16?i:31-i;
save('wave',wave);
for(const rate of [0,4,7]){
  const noise=blank();chain(noise,3);note(noise,3,0,25,0);
  noise.set([1,12,0,4,rate],0x1500);
  save('noise'+rate,noise);
}
// A short original two-section loop. The second bass chain is transposed.
const song=blank();
for(let c=0;c<4;c++) {
  chain(song,c); chain(song,c,c+4,1);
}
song.set([0,12,1,1],0x1500);
song.set([0,10,2,2],0x1510);
song.set([0,12,0,4],0x1520);
song.set([1,11,1,0,4],0x1530);
for(let j=0;j<2;j++) {
  const p=j*4;
  const lead=j?[32,37,39,44,42,39,37,32]:[37,32,40,32,44,40,32,35];
  lead.forEach((v,i)=>note(song,p,i*2,v,0));
  [25,32,28,32,25,32,28,35].forEach((v,i)=>note(song,p+1,i*2+1,v-5*j,1));
  [13,13,8,11].forEach((v,i)=>note(song,p+2,i*4,v,2));
  [0,2,4,6,8,10,12,14,15].forEach(i=>note(song,p+3,i,25,3));
}
song[0xe00+6*32+1]=251;
save('four',song);
for(let speed=1;speed<=3;speed++){
  const v=blank();chain(v,0);note(v,0,0,1,0);v.set([2,15,0,0,speed],0x1500);
  save('rate'+speed,v);
}
const swap=blank();
swap.set([2,15,0],0x1500);
for(let c=0;c<4;c++){chain(swap,c);note(swap,c,c,1,0);}
save('swap',swap);
const patch=blank();
chain(patch,0);patch.set([4,13,0,2,3],0x1500);
note(patch,0,0,49,0);save('fmTone',patch);
chain(patch,1);note(patch,1,4,25,1);
save('fmDuet',patch);
patch[0x150b]=1;patch[0x1510]=4;patch[0x151b]=2;
note(patch,0,1,0,255,21,9);note(patch,0,6,37,0,22,8);
save('fmPatch',patch);
const drums=blank();chain(drums,3);drums.set([5,15,0,2,0],0x1500);
for(let i=0;i<5;i++)note(drums,3,2*i,25+i,0);
save('fmDrums',drums);
for(let i=1;i<=5;i++){
  drums.set([5,15,0,2,i],0x1500+i*16);note(drums,3,2*i-1,37+i,i);
}
save('fmPitch',drums);
const ensemble=blank();
for(let c=0;c<4;c++){
  chain(ensemble,c);
  ensemble.set([4,12,0,2,1+c],0x1500+16*c);
  note(ensemble,c,0,37+c*5,c);
  note(ensemble,c,3,17+c*4,4+c);
  ensemble.set([c===3?1:0,12,1,1,4],0x1540+16*c);
}
ensemble.set([5,15,0,2,0],0x1580);
for(let i=0;i<5;i++)note(ensemble,3,i+6,25+i,8);
save('fmAll',ensemble);
const combined=blank();
chain(combined,0);
combined.set([0,13,2,4,0,0,0,0,0,0,2],0x1500);
combined.set([13,0,0,0,11,7,11,0x42,9,12,0,0,255,0,2,0],0x1600);
note(combined,0,0,25,0,4,0x47);
note(combined,0,3,32,0,16,0x14);
note(combined,0,6,37,0,14,2);
note(combined,0,9,0,255,25,0);
note(combined,0,12,29,0,25,1);
save('comboEcho',combined,Uint8Array.of(2,2,4,2,4,1,0,7));
const melody=blank();chain(melody,1);
melody.set([4,13,0,6,3,0,0,0,0,0,2,1],0x1500);
melody.set([12,0,0,0,9,7,0,0,6,12,0,0,255,0,2,0],0x1600);
note(melody,1,0,32,0);note(melody,1,4,37,0,22,3);
note(melody,1,8,25,0,4,0x37);note(melody,1,10,0,255,1,0);
save('fmTable',melody);
const drums2=blank();chain(drums2,0);chain(drums2,2);
drums2.set([5,13,0,1,0],0x1500);
for(let r=0;r<16;r+=2){
  note(drums2,0,r,r%4?26:25,0);
  note(drums2,2,r,29,0,21,6+r%8);
}
save('fmBeat',drums2);
for(let id=1;id<=25;id++)for(const mode of ['note','rest','table']){
  const v=blank();chain(v,0);
  const arg=[0,3,0,1,0x47,0x12,0xf8,1,3,2,180,0x87,2,0x84,3,4,0x23,16,0x55,2,1,9,5,0x80,0x82,0][id];
  v.set([4,3],0x1a10);
  note(v,0,0,25,0);note(v,0,2,mode==='rest'?0:32,0,mode==='table'?0:id,arg);
  note(v,0,5,37,0);
  if(mode==='table'){v[0x1509]=0;v.set([255,0,id,arg],0x1600);}
  save('cmd-'+id+'-'+mode,v);
}
if(process.argv[2]){
  const f=fs.readFileSync(process.argv[2]);
  assert.equal(f.length,6928);
  assert.deepEqual(Buffer.from(save('external',new Uint8Array(f.slice(16)),new Uint8Array(f.slice(7,15)))),f);
}
