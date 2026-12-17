// Run after "make site" with Playwright and Chrome installed.
const {chromium} = require('playwright');
const fs = require('node:fs'), assert = require('node:assert/strict');
const types = {html:'text/html',js:'application/javascript',wasm:'application/wasm',css:'text/css',png:'image/png',woff:'font/woff'};
const server = require('node:http').createServer((req,res) => {
  const url = req.url.replace(/^\/smsggdj\//,'').replace(/(^|\/)$/,'$1index.html');
  if (!/^(player\/)?[a-zA-Z0-9_.-]+$/.test(url) || !fs.existsSync('build/site/'+url)) {
    res.writeHead(404).end();return;
  }
  res.setHeader('content-type',types[url.split('.').pop()] || 'application/octet-stream');
  res.end(fs.readFileSync('build/site/'+url));
});
(async () => {
  const browser = await chromium.launch({channel:'chrome',headless:true});
  try {
    await new Promise(r=>server.listen(0,'127.0.0.1',r));
    const page = await browser.newPage({viewport:{width:1200,height:900}});
    page.setDefaultTimeout(5000);
    const errors = [];
    page.on('pageerror',err=>{errors.push(err.message);console.error(err.message);});
    page.on('dialog',d=>d.accept());
    const root = 'http://127.0.0.1:'+server.address().port+'/smsggdj/';
    await page.goto(root);
    await page.evaluate(()=>document.fonts.ready);
    console.log(await page.innerText('#error'));
    await page.waitForSelector('#power:enabled');
    await page.screenshot({path:'build/desktop.png',fullPage:true});
    for (const width of [320,390,770,1200]) {
      await page.setViewportSize({width,height:840});
      if(width===390)await page.screenshot({path:'build/mobile.png',fullPage:true});
      assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'overflow '+width);
    }
    const frames = n=>page.evaluate(n=>new Promise(resolve=>{
      const end=frames+n;
      const tick=()=>frames>=end?resolve():requestAnimationFrame(tick);
      tick();
    }),n);
    async function press(key,chord=false){
      if(chord) await page.keyboard.down('x');
      await page.keyboard.press(key,{delay:65});
      if(chord) await page.keyboard.up('x');
      await frames(12);
    }
    const read = offset => page.evaluate(offset=>new Uint8Array(machine.e.memory.buffer)[machine.e.machine_ram()+offset],offset);
    await page.click('#power');
    await page.waitForFunction(()=>running && frames>6);
    for(let i=0;i<2;i++) {await press('z');await press('ArrowRight',true);}
    await press('z');
    assert.equal(await read(256),16);
    await press('Enter');
    assert.equal(await read(0x1b00),1);
    await press('Enter');
    await press('ArrowLeft',true);await press('ArrowLeft',true);
    await press('ArrowDown',true);await frames(30);
    await press('z',true);await press('z');await press('z');
    await frames(145);
    console.log(await page.innerText('#status'));
    assert.match(await page.innerText('#status'),/1 saved/);
    await page.reload();
    await page.waitForSelector('#power:enabled');
    assert.match(await page.innerText('#status'),/1 saved/);
    const [download] = await Promise.all([page.waitForEvent('download'),page.click('#backup')]);
    const data = fs.readFileSync(await download.path());
    assert.equal(require('../../tools/smdj4.js').readSav(data)[0].block[256],16);
    await page.selectOption('#model',{index:2});
    await page.waitForFunction(()=>machine.model===2);
    assert.match(await page.innerText('#status'),/Empty/);
    await page.setInputFiles('#file',{name:'test.sav',mimeType:'application/octet-stream',buffer:data});
    await page.waitForFunction(()=>document.querySelector('#status').textContent.startsWith('1 saved'));
    const [player] = await Promise.all([page.waitForEvent('popup'),page.click('nav a[href="./player/"]')]);
    assert.equal(player.url(),root+'player/');
    await player.click('#play');
    await player.waitForFunction(()=>document.querySelector('#time').textContent!=='0:00.0');
    await player.click('#tracker');
    await player.waitForSelector('#power:enabled');
    assert.equal(player.url(),root);
    assert.deepEqual(errors,[]);
    console.log('PASS: edit, play, save, reload, export, SMS import, Player playback and return');
  }finally{await browser.close();server.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
