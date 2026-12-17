'use strict';
const $ = id => document.getElementById(id);
const screen2d = $('screen').getContext('2d', {alpha:false});
const padButtons = [...document.querySelectorAll('[data-bit]')];
const keys = {ArrowUp:1, ArrowDown:2, ArrowLeft:4, ArrowRight:8, KeyZ:16, KeyX:32, Enter:64};
const held = new Map(), changes = [];
let core, roms, machine, audio, gain, link, running = false, busy = false;
let mask = 0, current = 0, frames = 0;
const encode = data => btoa(String.fromCharCode(...data));
const decode = str => Uint8Array.from(atob(str), c => c.charCodeAt(0));

function message(text) { $('status').textContent = text; }
function error(err) { $('error').textContent = err.message; }
async function fetchFile(path) {
  const res = await fetch(path,{cache:'no-cache'});
  if (!res.ok) throw Error('Cannot load ' + path + '. Please reload.');
  return res.arrayBuffer();
}

function validate(bytes) {
  const {songs,invalid} = cartSongs(bytes);
  if (invalid.length || songs.some((song,i) => song.i !== i))
    throw Error('Incomplete or damaged cartridge. Check it in the Save Tool.');
  return songs.length;
}

// Two consoles, one cartridge per console (both SMS timings share SRAM).
// Wait for a stable directory and heap: a ROM save spans multiple frames.
function persist() {
  const m = machine;
  if (!m || m.locked || m.sram.every((v,i) => v === m.saved[i])) return;
  try {
    const count = validate(m.sram);
    if (localStorage.getItem(m.key) !== m.original) {
      m.locked = true;
      message('Cartridge changed in another tab. Download your .sav before reloading.');
      return;
    }
    const data = encode(m.sram);
    localStorage.setItem(m.key,data);
    m.original = data;
    m.saved.set(m.sram);
    message(count + ' saved slot(s) in this browser. Use FILES → LOAD to open.');
  } catch (err) {
    message('Not saved to browser. Check your cartridge and download a backup.');
  }
}
function checkSave() {
  const m = machine;
  if (m.sram.some((v,i) => v !== m.last[i])) {
    m.last.set(m.sram);
    m.stable = 0;
  } else if (++m.stable === 3) persist();
}

async function boot(model, imported) {
  const ext = model ? 'sms' : 'gg', key = 'smsggdj:sram:' + ext;
  const rom = new Uint8Array(await fetchFile(roms[ext]));
  if (rom.length !== 131072) throw Error('Incorrect ROM size');
  const e = new WebAssembly.Instance(core).exports;
  e._initialize();
  const ram = new Uint8Array(e.memory.buffer);
  ram.set(rom,e.rom_buffer());
  const sram = ram.subarray(e.save_buffer(), e.save_buffer()+32768);
  let original = null, locked = false;
  try { original = localStorage.getItem(key); } catch { locked = true; }
  sram.set(SMDJ4.buildSav([],32));
  if (imported) {
    validate(imported);
    sram.set(imported);
    if (imported.length === 8192) sram.set(imported.subarray(0x1f60,0x1f6a),0x3f60);
  } else if (original !== null) {
    try {
      const bytes = decode(original);
      if (bytes.length !== 32768) throw Error();
      validate(bytes);
      sram.set(bytes);
    } catch {
      locked = true;
    }
  }
  e.boot(model,48000);
  for (let i=0; i<200; ++i) e.run_frame(0);
  const width = model ? 256 : 160, height = model ? 192 : 144;
  const pixels = new Uint8ClampedArray(e.memory.buffer,e.pixels(),width*height*4);
  const count = validate(sram);
  machine = {model,e,sram,key,original,locked,stable:0,last:sram.slice(),saved:sram.slice(),
    image:new ImageData(pixels,width,height)};
  $('screen').width = width;
  $('screen').height = height;
  $('screen').classList.toggle('sms',!!model);
  screen2d.putImageData(machine.image,0,0);
  message(locked ? 'Storage unavailable or invalid. Download your .sav to keep changes.' :
    count ? count+' saved slot(s). Open with FILES → LOAD.' : 'Empty cartridge · saved in this browser.');
  if (imported) {
    machine.saved.fill(0);
    persist();
  }
  $('power').textContent = 'Start tracker';
}

function clearInputs() {
  held.clear();
  changes.length = mask = current = 0;
  for (const button of padButtons) button.classList.remove('held');
}
function input(id,bit) {
  if (!running) return;
  if (bit) held.set(id,bit); else held.delete(id);
  let next = 0;
  for (const value of held.values()) next |= value;
  // Even a quick tap between two audio requests must reach the ROM.
  if (mask !== next) changes.push(next,next);
  mask = next;
}
window.addEventListener('keydown',ev => {
  if (!running || !keys[ev.code] || ev.altKey || ev.ctrlKey || ev.metaKey ||
      ev.target.closest('select,input,button,a,summary')) return;
  ev.preventDefault();
  if (!ev.repeat) input(ev.code,keys[ev.code]);
});
window.addEventListener('keyup',ev => input(ev.code,0));
window.addEventListener('blur',clearInputs);
for (const button of padButtons) {
  button.oncontextmenu = ev => ev.preventDefault();
  button.onpointerdown = ev => {
    ev.preventDefault();
    button.setPointerCapture(ev.pointerId);
    input(ev.pointerId,+button.dataset.bit);
  };
  button.onlostpointercapture = ev => input(ev.pointerId,0);
  button.onclick = ev => {
    if (ev.detail === 0) { input('tap',+button.dataset.bit); input('tap',0); }
  };
}
function gamepad() {
  const pad = navigator.getGamepads?.()[0];
  if (pad?.mapping !== 'standard') return 0;
  return [12,13,14,15,0,1,9].reduce((bits,k,i) =>
    bits | (pad.buttons[k]?.pressed ? 1<<i : 0),0);
}

function frame() {
  if (changes.length) current = changes.shift();
  const pad = current | gamepad();
  for (const button of padButtons) button.classList.toggle('held',!!(pad & +button.dataset.bit));
  const {e,image} = machine;
  const count = e.run_frame(pad);
  const pcm = new Float32Array(e.memory.buffer,e.samples(),count*2).slice();
  link.postMessage({pcm,status:{}},[pcm.buffer]);
  screen2d.putImageData(image,0,0);
  if (++frames % 10 === 0) checkSave();
}

async function start() {
  audio = new AudioContext({sampleRate:48000});
  await audio.resume();
  await audio.audioWorklet.addModule('output.js');
  const node = new AudioWorkletNode(audio,'smdj-output',{outputChannelCount:[2]});
  gain = audio.createGain();
  gain.gain.value = +$('volume').value/100;
  node.connect(gain).connect(audio.destination);
  const channel = new MessageChannel();
  link = channel.port1;
  link.onmessage = () => {
    if (!running) return;
    try { frame(); }
    catch (err) { pause(); error(err); }
  };
  node.port.postMessage({link:channel.port2},[channel.port2]);
  running = true;
  $('power').textContent = 'Pause';
  $('power').classList.add('running');
}
function pause() {
  running = false;
  clearInputs();
  link?.close();
  audio?.close();
  audio = gain = link = null;
  persist();
  $('power').textContent = 'Resume';
  $('power').classList.remove('running');
}
$('volume').oninput = () => {
  if (gain) gain.gain.setTargetAtTime(+$('volume').value/100,audio.currentTime,0.01);
};
function lock(value) {
  busy = value;
  for (const id of ['model','power','import','backup']) $(id).disabled = value || !machine;
}
async function action(fn) {
  if (busy) return;
  lock(true);
  $('error').textContent = '';
  try { await fn(); }
  catch (err) {
    if (audio) pause();
    error(err);
  } finally {
    if (machine) $('model').selectedIndex = machine.model;
    lock(false);
  }
}
$('power').onclick = () => action(() => running ? pause() : start());
$('model').onchange = () => action(async () => {
  const model = $('model').selectedIndex;
  if (model === machine.model || !confirm('Switch console? Unsaved edits will be lost.')) return;
  pause();
  await boot(model);
});
$('import').onclick = () => $('file').click();
$('file').onchange = () => action(async () => {
  const file = $('file').files[0];
  if (!file) return;
  $('file').value = '';
  const data = await readInput(file);
  validate(data);
  if (!confirm('Replace this console’s entire cartridge and restart? Download a backup first if you need it.')) return;
  pause();
  await boot(machine.model,data);
});
$('backup').onclick = () => {
  try {
    validate(machine.sram);
    const a = document.createElement('a');
    a.href = URL.createObjectURL(new Blob([machine.sram]));
    a.download = 'smsggdj-' + (machine.model ? 'sms' : 'gg') + '.sav';
    a.click();
    setTimeout(() => URL.revokeObjectURL(a.href),30000);
  } catch (err) { error(err); }
};
document.addEventListener('visibilitychange',() => {
  if (document.hidden && running) pause();
});
window.addEventListener('pagehide',() => { if (machine) pause(); });
action(async () => {
  [core,roms] = await Promise.all([
    fetchFile('core.wasm').then(data => WebAssembly.compile(data)),
    fetchFile('roms.json').then(data => JSON.parse(new TextDecoder().decode(data)))
  ]);
  if (roms.version !== 'local') $('version').textContent = ' ' + roms.version;
  await boot(0);
});
