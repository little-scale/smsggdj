const fs=require('node:fs'),cp=require('node:child_process');
const take=fs.mkdtempSync('reference/take-');
const read=path=>fs.readFileSync(path+'.csv','utf8').trim().split('\n').slice(1).map(x=>x.split(',').map(Number));
function measure(file){
  const buf=fs.readFileSync(file+'.wav'), result=[];
  for(let i=44;i<buf.length;i+=4*44100*4){
    let sum=0,peak=0,n=0;
    for(let j=i;j<Math.min(buf.length,i+4*44100*4);j+=2){
      let v=buf.readInt16LE(j);sum+=v*v;n++;peak=Math.max(peak,Math.abs(v));
    }
    result.push([+Math.sqrt(sum/n).toFixed(3),peak]);
  }
  return result;
}
console.log(take);
const report=[];
for(const m of ['sms','gg','pal']) for(const name of require('./cases.js').filter(n=>!process.argv[2]||n.startsWith(process.argv[2]))){
  const base=m+'-'+name, ref='reference/'+base, out=take+'/'+base;
  const log=fs.readFileSync(ref+'.log','utf8');
  const seed=Number(log.match(/start seed=(\d+)/)[1]);
  const args=['--out',out+'.wav','--trace',out+'.csv','--seconds',['four','external'].includes(name)?30:2,'--rate',44100,...(m==='pal'?['--pal']:['--system',m])];
  if(name.startsWith('fm'))args.push('--fm','on');
  if(/^(ramp|speed)/.test(name))args.push('--rom',m==='gg'?'build/ramp.gg':'build/ramp.sms');
  args.push('--seed',seed,'build/'+name.replace('ramp','kit')+'.smdj4');
  const settings=JSON.parse(cp.execFileSync('build/smdj-player',args));
  const a=read(ref),b=read(out);
  const i=a.findIndex((x,j)=>!b[j]||b[j][2]!==x[2]||b[j][3]!==x[3]);
  const matched=i<0?a.length:i;
  const deltas=a.slice(0,matched).map((x,j)=>+(1000*(b[j][1]-x[1])/settings.clock).toFixed(4)).sort((a,b)=>a-b);
  const timing=deltas.length?[deltas[0],deltas[Math.floor(deltas.length/2)],deltas.at(-1)]:[];
  const first=matched<a.length||matched<b.length?[a[matched],b[matched]]:null;
  const data={base,settings,romSHA256:log.split('\n')[0],args,reference:a.length,candidate:b.length,matched,first,timing,referenceWindows:measure(ref),candidateWindows:measure(out)};
  report.push(data);
  console.log(base,matched,a.length,b.length,first||'',timing,data.referenceWindows[0],data.candidateWindows[0]);
}
fs.writeFileSync(take+'/comparison.json',JSON.stringify(report,null,2));
