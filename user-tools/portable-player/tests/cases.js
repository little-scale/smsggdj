module.exports=[
  ...require('./vectors.json'),
  ...Array.from({length:25},(_,i)=>['note','rest','table'].map(mode=>'cmd-'+(i+1)+'-'+mode)).flat(),
  ...(process.env.COMPARE_EXTERNAL?['external']:[])
];
