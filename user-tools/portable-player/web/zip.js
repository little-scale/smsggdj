// Store WAVs without recompression. Blob parts can share their backing data
// with the individual download links. Filenames are fixed ASCII output names.
function wavZip(buffers,names){
  const table=Uint32Array.from({length:256},(_,c)=>{
    for(let i=0;i<8;i++)c=(c>>>1)^((c&1)?0xedb88320:0);
    return c;
  });
  const body=[],directory=[];
  let offset=0,size=0;
  for(let i=0;i<buffers.length;i++){
    const data=new Uint8Array(buffers[i]),name=new TextEncoder().encode(names[i]+'.wav');
    let crc=0xffffffff;
    for(const byte of data)crc=(crc>>>8)^table[(crc^byte)&255];
    const h=new DataView(new ArrayBuffer(30));
    h.setUint32(0,0x04034b50,true);h.setUint16(4,20,true);
    h.setUint16(12,33,true); // DOS date 1980-01-01
    h.setUint32(14,~crc,true);
    h.setUint32(18,data.length,true);h.setUint32(22,data.length,true);
    h.setUint16(26,name.length,true);
    const central=new DataView(new ArrayBuffer(46));
    central.setUint32(0,0x02014b50,true);central.setUint16(4,20,true);
    new Uint8Array(central.buffer,6).set(new Uint8Array(h.buffer,4));
    central.setUint32(42,offset,true);
    body.push(h,name,data);directory.push(central,name);
    offset+=30+name.length+data.length;size+=46+name.length;
  }
  const end=new DataView(new ArrayBuffer(22));
  end.setUint32(0,0x06054b50,true);
  end.setUint16(8,buffers.length,true);end.setUint16(10,buffers.length,true);
  end.setUint32(12,size,true);end.setUint32(16,offset,true);
  return new Blob([...body,...directory,end],{type:'application/zip'});
}
