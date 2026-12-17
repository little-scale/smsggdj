const {chromium}=require('playwright'),fs=require('node:fs'),path=require('node:path'), url=require('node:url');
const assert=require('node:assert/strict'),cp=require('node:child_process');
const dir=fs.mkdtempSync(path.resolve('build/browser-'));
const pageFile=dir+'/SMSGGDJ.html';
fs.copyFileSync('dist/SMSGGDJ.html',pageFile);
(async()=>{
 const browser=await chromium.launch({channel:'chrome',headless:true});
 const server=require('node:http').createServer((req,res)=>{
   res.writeHead(200,{'content-type':'text/html'});res.end(fs.readFileSync(pageFile));
 });
 try{
  for(const hosted of [false,true]){
   const ctx=await browser.newContext({offline:!hosted,acceptDownloads:true});
   const p=await ctx.newPage(),errors=[];
   p.on('pageerror',e=>{errors.push(e.message);console.log(e.message);});
   p.on('console',m=>{if(m.type()==='error')console.log(m.text());});
   if(hosted)await new Promise(r=>server.listen(0,'127.0.0.1',r));
   await p.goto(hosted?'http://127.0.0.1:'+server.address().port:url.pathToFileURL(pageFile).href);
   p.setDefaultTimeout(4500);
   await p.evaluate(()=>document.fonts.ready);
   assert.doesNotMatch(await p.innerText('body'),/afterglow/i);
   assert(await p.evaluate(()=>document.fonts.check('16px SMSGGDJ')));
   assert.equal(await p.locator('#colour option').count(),8);
   if(!hosted){
     await p.selectOption('#fm','on');
     for(const width of [320,390,550,736,821,960,1280]){
       await p.setViewportSize({width,height:width>900?1050:844});
       await p.evaluate(()=>new Promise(resolve=>requestAnimationFrame(()=>requestAnimationFrame(()=>resolve()))));
       await p.click('#phraseView');
       assert(await p.evaluate(()=>document.querySelector('main').scrollWidth<=document.querySelector('main').clientWidth),'phrase overflow at '+width);
       if([390,1280].includes(width))await p.screenshot({path:'build/preview-ph'+width+'.png'});
       await p.click('#songView');
       if([390,1280].includes(width))await p.screenshot({path:'build/preview-'+width+'.png'});
       assert(await p.evaluate(()=>['body','main'].every(s=>{
         const el=document.querySelector(s);return el.scrollWidth<=el.clientWidth;
       })),'horizontal overflow at '+width);
     }
     await p.selectOption('#fm','off');
   }
   await p.selectOption('#colour',{index:3});
   assert.equal(await p.evaluate(()=>getComputedStyle(document.documentElement).color),'rgb(0, 255, 255)');
   await p.click('#next');
   assert.equal(await p.locator('#prev span').evaluate(el=>new DOMMatrix(getComputedStyle(el).transform).a),-1);
   await p.locator('.song-row').first().press('ArrowDown');
   await p.keyboard.press('Enter');
   assert.equal(await p.inputValue('#row'),'09');
   await p.click('#prev');await p.locator('.song-row').first().click();
   assert.equal(await p.inputValue('#row'),'00');
   await p.click('#s2');assert.equal(await p.textContent('#track0'),'..');
   await p.click('#all');assert.equal(await p.textContent('#track0'),'T1');
   await p.click('#play');
   await p.waitForFunction(()=>document.getElementById('status').textContent==='Playing',null,{timeout:5000})
     .catch(async e=>{console.log(await p.textContent('#status'),await p.textContent('#notice'));throw e;});
   await p.waitForSelector('.song-row .current');
   await p.click('#phraseView');
   await p.waitForFunction(()=>document.querySelector('#phrases .current').textContent.startsWith('02 '));
   assert.equal(await p.locator('#phrases .current').count(),4);
   await p.click('#songView');
   if(!hosted){
     await p.waitForFunction(()=>document.getElementById('time').value!=='0:00.0');
     await p.screenshot({path:'build/preview-play.png'});
   }
   await p.evaluate(()=>{const t=performance.now();while(performance.now()-t<300){}});
   await p.click('#pause');
   await p.waitForSelector('#pause:has-text("Resume")');
   await p.click('#pause');await p.click('#stop');
   await p.setInputFiles('#file',{name:'bad.smdj4',mimeType:'application/octet-stream',buffer:Buffer.alloc(34)});
   await p.waitForSelector('#notice:has-text("Save Tool")');
   await p.setInputFiles('#file','build/four.smdj4');
   await p.waitForSelector('#name:has-text("four")');
   await p.selectOption('#machine',{index:2});
   await p.click('#m1');await p.check('#stems');
   await p.fill('#duration','2');await p.click('#render');
   await p.waitForSelector('#downloads a:nth-child(6)');
   const dest=fs.mkdtempSync(path.resolve('build/compare-'));
   cp.execFileSync('build/smdj-player',['--system','gg','--mask','13','--out',dest+'/Mix.wav','--stems',dest+'/all','--seconds','2','build/four.smdj4']);
   for(const file of ['Mix','T1','T2','T3','NO']){
     const download=p.waitForEvent('download');
     await p.getByText(file+'.wav',{exact:true}).click();
     const data=fs.readFileSync(await (await download).path());
     assert(data.equals(fs.readFileSync(dest+(file==='Mix'?'/':'/all/')+file+'.wav')));
   }
   await p.fill('#duration','3600');assert(await p.isDisabled('#render'));
   await p.fill('#duration','110');await p.fill('#seek','3600');
   await p.click('#render');await p.click('#cancel');
   assert.equal(await p.locator('#downloads a').count(),6);
   assert.equal(await p.textContent('#progress'),'Cancelled.');
   const bank=fs.readFileSync('build/pool.bin');
   const start=bank.readUInt16LE(9)-0x8000;
   bank.fill(0x0f,start,start+bank.readUInt16LE(11));
   fs.writeFileSync(dest+'/custom.bin',bank);
   await p.setInputFiles('#bankFile',dest+'/custom.bin');
   await p.waitForSelector('#bankName:has-text("custom.bin")');
   await p.setInputFiles('#bankFile',{name:'bad.bin',mimeType:'application/octet-stream',buffer:Buffer.alloc(98304)});
   await p.waitForSelector('#bankError:has-text("retained")');
   await p.setInputFiles('#file','build/kit0.smdj4');
   await p.waitForSelector('#notice:has-text("KIT timing approximate")');
   await p.fill('#duration','1');await p.uncheck('#stems');await p.click('#render');
   const custom=p.waitForEvent('download');
   await p.getByText('Mix.wav',{exact:true}).click();
   cp.execFileSync('build/smdj-player',['--system','gg','--bank',dest+'/custom.bin','--out',dest+'/kit.wav','--seconds','1','build/kit0.smdj4']);
   assert(fs.readFileSync(await (await custom).path()).equals(fs.readFileSync(dest+'/kit.wav')));
   await p.click('#stock');await p.waitForSelector('#bankName:has-text("Built-in")');
   await p.setInputFiles('#file','dist/FM-test.smdj4');
   await p.waitForSelector('#notice:has-text("Turn FM sound on")');
   await p.selectOption('#fm','on');
   assert.equal(await p.locator('.channel:visible').count(),13);
   await p.click('#play');
   await p.waitForFunction(()=>parseFloat(document.getElementById('level4').style.width)>0);
   await p.click('#stop');
   await p.click('#s12');
   await p.check('#stems');await p.fill('#duration','2');await p.click('#render');
   await p.waitForSelector('#downloads a:nth-child(15)');
   cp.execFileSync('build/smdj-player',['--system','gg','--fm','on','--mask','4096','--out',dest+'/fm.wav','--stems',dest+'/fm','--seconds','2','dist/FM-test.smdj4']);
   for(const file of ['Mix','T1','T2','T3','NO','F1','F2','F3','F4','BD','SD','TT','TC','HH']){
     // Read the rendered links directly: browsers throttle bulk downloads.
     const link=p.getByText(file+'.wav',{exact:true});
     assert((await link.getAttribute('download')).endsWith('-'+file+'.wav'));
     const data=Buffer.from(await link.evaluate(async a=>{
       const blob=await (await fetch(a.href)).blob();
       return new Promise(resolve=>{
         const reader=new FileReader();
         reader.onload=()=>resolve(reader.result.split(',')[1]);reader.readAsDataURL(blob);
       });
     }),'base64');
     assert(data.equals(fs.readFileSync(dest+(file==='Mix'?'/fm.wav':'/fm/'+file+'.wav'))),file);
     assert(data.subarray(44).some(Boolean),file+' silent');
   }
   await p.selectOption('#fm','off');
   assert.equal(await p.locator('.channel:visible').count(),4);
   assert.equal(await p.textContent('#track0'),'T1');
   await p.click('#demo');
   assert.equal(await p.textContent('#name'),'');
   assert.equal(await p.textContent('#label'),'Built-in demo');
   const S=require('../../../tools/smdj4.js');
   function slot(name){
     const data=fs.readFileSync('build/'+name+'.smdj4');
     return {block:data.subarray(16),echo:data.subarray(7,15),name:Buffer.from(name)};
   }
   const cart=S.buildSav([slot('tone'),null,slot('four'),slot('wave')],32);
   cart[32+3*32+6]^=1;
   const upload=async(name,buffer)=>p.setInputFiles('#file',{name,mimeType:'application/octet-stream',buffer:Buffer.from(buffer)});
   await upload('test.sav',cart);
   await p.waitForSelector('#name:has-text("tone")');
   assert.equal(await p.locator('#slots option').count(),2);
   assert.match(await p.textContent('#skipped'),/03/);
   await p.selectOption('#slots','2');
   assert.equal(await p.textContent('#name'),'four');
   await upload('bad.sav',Buffer.alloc(8192));
   await p.waitForSelector('#notice:has-text("Expected")');
   assert.equal(await p.textContent('#name'),'four');
   await upload('test.srm.gz',require('node:zlib').gzipSync(cart));
   await p.waitForSelector('#name:has-text("tone")');
   await p.selectOption('#repeat','once');await p.click('#play');
   await p.waitForSelector('#status:has-text("Finished")');
   await p.selectOption('#units','loops');
   await p.locator('#gain0').evaluate(s=>{s.value=50;s.dispatchEvent(new Event('input'));});
   await p.click('#render');
   await p.waitForSelector('#downloads a:has-text("zip")');
   const zip=p.waitForEvent('download');
   await p.getByText('All WAVs.zip').click();
   const archive=await (await zip).path();
   cp.execFileSync('unzip',['-t',archive]);
   const extract=file=>cp.execFileSync('unzip',['-p',archive,file+'.wav']);
   const tone=extract('T1'),mixed=extract('Mix');
   assert.equal(tone.length,mixed.length);
   assert(tone.length>4*48000*1.5&&tone.length<4*48000*1.7);
   assert(tone.subarray(44).some(Boolean));
   for(let i=44;i<tone.length;i+=2)assert.equal(mixed.readInt16LE(i),Math.trunc(tone.readInt16LE(i)/2)||0);
   await p.click('#demo');assert(await p.isHidden('#cart'));
   assert.equal(await p.inputValue('#gain0'),'100');
   assert.deepEqual(errors,[]);
   console.log(hosted?'hosted':'offline','live phrases, transport, 4/13 stems, PCM equality, limits, banks, saves, gain, ZIP and loop export OK');
   await ctx.close();
  }
 }finally{server.close();await browser.close();}
})().catch(e=>{console.error(e);process.exitCode=1;});
