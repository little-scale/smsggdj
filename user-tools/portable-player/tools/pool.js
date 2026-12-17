const fs=require('node:fs'), crypto=require('node:crypto');
const pool=fs.readFileSync('build/pool.bin');
if(crypto.createHash('sha256').update(pool).digest('hex')!=='e1f8d6569b7a67fb05736437ca0070bd88c4840078a73bce82b461df311c8591')throw Error('Not the v0.48 sample bank');
fs.writeFileSync('build/pool.c','#include <stdint.h>\nconst uint8_t stock_pool[] = {\n'+pool.join(',').replace(/((?:\d+,){32})/g,'$1\n')+'};\n');
