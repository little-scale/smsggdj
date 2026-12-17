// Stage one self-contained Pages artifact. No runtime requests to the GitHub API.
const fs = require('node:fs');
const {execFileSync} = require('node:child_process');
const {createHash} = require('node:crypto');
const path = require('node:path');
const site = path.resolve('build/site');
const player = '../portable-player';
const sha = data => createHash('sha256').update(data).digest('hex');

function release() {
  const gh = (...args) => execFileSync('gh', args);
  const info = JSON.parse(gh('api', 'repos/{owner}/{repo}/releases/latest'));
  if (info.draft || info.prerelease || !/^v[0-9]+(?:\.[0-9]+)+$/.test(info.tag_name))
    throw Error('Expected a numbered stable release');
  return {
    version: info.tag_name,
    read(ext) {
      const name = 'smsggdj_' + info.tag_name.replaceAll('.', '_') + '.' + ext;
      const asset = info.assets.find(a => a.name === name);
      if (!asset || asset.size !== 131072) throw Error('Missing or incompatible ' + name);
      const data = gh('release','download',info.tag_name,'--pattern',name,'--output','-');
      if ('sha256:' + sha(data) !== asset.digest) throw Error('Checksum mismatch: ' + name);
      return data;
    }
  };
}

const source = process.argv[2] === '--release' ? release() : {
  version: 'local', read: ext => fs.readFileSync('../../build/smsggdj.' + ext)
};
const manifest = {version: source.version};
fs.mkdirSync(site + '/player', {recursive:true});
for (const ext of ['gg','sms']) {
  const data = source.read(ext);
  if (data.length !== 131072 || data.toString('ascii',0x7ff0,0x7ff8) !== 'TMR SEGA')
    throw Error('Expected a 128 KiB Sega cartridge: ' + ext);
  const name = 'smsggdj-' + sha(data).slice(0,16) + '.' + ext;
  manifest[ext] = name;
  fs.writeFileSync(site + '/' + name, data);
  console.log(source.version, name, sha(data));
}
fs.writeFileSync(site + '/roms.json', JSON.stringify(manifest));
fs.cpSync('web',site,{recursive:true});
for (const file of ['tracker.woff','output.js','cart.js'])
  fs.copyFileSync(player+'/web/'+file,site+'/'+file);
for (const file of ['rle.js','smdj4.js']) fs.copyFileSync('../../tools/'+file,site+'/'+file);
fs.copyFileSync('../../art/smsggdj-logo.png',site+'/logo.png');
fs.copyFileSync(player+'/dist/SMSGGDJ.html',site+'/player/index.html');
for (const song of ['Afterglow','FM-test'])
  fs.copyFileSync(player+'/dist/'+song+'.smdj4',site+'/player/'+song+'.smdj4');

// Offer corresponding source and notices right beside the compiled core.
fs.copyFileSync('vendor/smsplus/COPYING',site+'/GPL.txt');
execFileSync('zip',['-q','-r','-FS',site+'/source.zip','LICENSE','user-tools/tracker/Makefile',
  'user-tools/tracker/machine.c','user-tools/tracker/vendor','user-tools/tracker/README.md',
  'user-tools/tracker/web','user-tools/tracker/package.js','user-tools/tracker/test.js','user-tools/tracker/browser.js',
  'user-tools/portable-player/vendor/emu2413','user-tools/portable-player/web',
  'tools/rle.js','tools/smdj4.js','art/smsggdj-logo.png','-x','*.DS_Store','*.wasm'],{cwd:'../..'});
