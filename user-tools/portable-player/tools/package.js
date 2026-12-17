const fs=require('node:fs');
const read=path=>fs.readFileSync(path,'utf8');
const colours=read('../../src/vdp.asm').split('pal_presets:')[1].split('\n\n')[0];
const rgb=n=>'#'+[0,2,4].map(s=>((n>>s&3)*5).toString(16)).join('');
const palettes=Array.from(colours.matchAll(/\.db \$(\w+), \$(\w+)\s*; (\w+):/g),
  ([,bg,fg,name])=>[name,rgb(parseInt(bg,16)),rgb(parseInt(fg,16))]);
if(palettes.length!==8)throw Error('Expected the eight tracker palettes');
const html=read('web/index.html').replace(/@@(.*?)@@/g,(_,key)=>{
  if(key==='NOTICES')return read('NOTICES')+'\n'+read('vendor/emu2413/LICENSE');
  if(key==='palettes')return JSON.stringify(palettes);
  if(key==='cart')return [read('../../tools/rle.js'),read('../../tools/smdj4.js').split('// ---- node self-test')[0],read('web/cart.js')].join('\n');
  if(key==='worker.js')return JSON.stringify(read('web/zip.js')+'\n'+read('web/worker.js')).replaceAll('</','<\\/');
  if(key==='logo.png')return fs.readFileSync('../../art/smsggdj-logo.png').toString('base64');
  if(key==='styles.css')return read('web/styles.css').replace('FONT_DATA',fs.readFileSync('web/tracker.woff').toString('base64'));
  if(key.endsWith('.js'))return JSON.stringify(read('web/'+key)).replaceAll('</','<\\/');
  return fs.readFileSync('build/'+key).toString('base64');
});
fs.mkdirSync('dist',{recursive:true});
fs.writeFileSync('dist/SMSGGDJ.html',html);
fs.copyFileSync('build/four.smdj4','dist/Afterglow.smdj4');
fs.copyFileSync('build/fmAll.smdj4','dist/FM-test.smdj4');
