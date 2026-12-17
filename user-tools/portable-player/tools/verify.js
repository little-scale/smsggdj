// Check actual tracker dependencies, not the current branch name.
const fs=require('node:fs'),crypto=require('node:crypto');
const sources={
  'maketables.py':'3fff81653fd7c95dd2f56069fcb0e1d8611d5a08799a123c916d91698e7de40e',
  'smsggdj_sample.py':'13709f91657ac59074c78069e6ad6a245f472119fe46cda2cd0349865974d8f6',
  'makefont.py':'f65d973a09a83caadcc4fcdf69a85a21da542e4c5c65fc46e5c0f3b5c5b89e79',
  'smdj4.js':'b724f7b19e56ba968e4497553b6a18b445df745dd3d689583bb2f19be5a1c112'
};
for(const [name,hash] of Object.entries(sources)){
  if(crypto.createHash('sha256').update(fs.readFileSync('../../tools/'+name)).digest('hex')!==hash)
    throw Error(name+' changed since 00418d9. Review against the v0.48 baseline before rebuilding.');
}
