// Exercise the v0.48 ROMs with normal controller input, never patch their RAM.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const S = require('../../tools/smdj4.js');
const manifest = require('./build/site/roms.json');
const core = new WebAssembly.Module(fs.readFileSync('build/site/core.wasm'));
function boot(model,save) {
  const e = new WebAssembly.Instance(core).exports;
  e._initialize();
  const bytes = new Uint8Array(e.memory.buffer);
  bytes.set(fs.readFileSync('build/site/'+(model ? manifest.sms : manifest.gg)),e.rom_buffer());
  const cart = bytes.subarray(e.save_buffer(),e.save_buffer()+32768);
  cart.set(save);
  e.boot(model,48000);
  const ram = bytes.subarray(e.machine_ram(),e.machine_ram()+8192);
  function run(button=0,n=6) {
    let peak = 0;
    while(n--) {
      const count = e.run_frame(button);
      assert(count>790 && count<980);
      const audio = new Float32Array(e.memory.buffer,e.samples(),count*2);
      for (const x of audio) peak = Math.max(peak,Math.abs(x));
    }
    return peak;
  }
  function tap(b){run(b);run();}
  function chord(b){run(32,2);run(32+b,4);run(32,2);run();}
  function files(){chord(2);run(0,40);chord(16);run(0,20);}
  function load(){
    files();tap(2);tap(16);run(0,20);tap(16);run(0,100);chord(1);run(0,20);
    assert.equal(ram[0x1d39],0);
  }
  run(0,200);
  assert(new Set(new Uint32Array(e.memory.buffer,e.pixels(),model?49152:23040)).size>=2);
  return {ram,cart,tap,chord,run,files,load};
}

for(let model=0;model<3;model++){
  const {ram,cart,tap,chord,run,files} = boot(model,S.buildSav([],32));
  tap(16);chord(8);tap(16);chord(8);tap(16);
  assert.equal(ram[0x1d39],2);
  assert.equal(ram[256],16);
  assert(run(64,12)>0.01);
  assert.equal(ram[0x1b00],1);
  run();tap(64);chord(4);chord(4);
  files();tap(16);run(0,20);tap(16);run(0,140);
  const song=S.readSav(cart)[0];
  assert(song.checksumOK && song.block[256]===16);
  const reloaded=boot(model,cart);
  reloaded.load();
  assert.equal(reloaded.ram[256],16);

  // Isolate a melodic YM2413 attack; the same instrument is silent with FM off.
  song.block.set([4,13,0,2,3],0x1500);
  song.block.set([49,0,0,0],256);
  for (const fm of [0,1]) {
    const video = model===2?1:2;
    const config = Uint8Array.of(67,70,0,0,video,fm,video+fm);
    const player=boot(model,S.buildSav([song],32,config));
    player.load();
    const peak=player.run(64,12);
    assert(fm ? peak>0.05 : peak===0,'FM '+fm+' peak '+peak);
  }
  console.log(['Game Gear','SMS NTSC','SMS PAL'][model]+': PSG, save/load and FM passed');
}
