const table=Uint32Array.from({length:256},(_,i)=>{
  for(let bit=0;bit<8;bit++)i=i&1?(i>>>1)^0xedb88320:i>>>1;
  return i>>>0;
});

export function makeZip(files) {
  const encode=new TextEncoder(), chunks=[], directory=[];
  let offset=0, directorySize=0;
  for(const [name,value] of files){
    const bytes=typeof value==='string'?encode.encode(value):value;
    const filename=encode.encode(name);
    let crc=0xffffffff;
    for(const b of bytes)crc=(crc>>>8)^table[(crc^b)&255];
    crc=(crc^0xffffffff)>>>0;
    const local=new Uint8Array(30+filename.length), central=new Uint8Array(46+filename.length);
    const l=new DataView(local.buffer), c=new DataView(central.buffer);
    l.setUint32(0,0x04034b50,true);l.setUint16(4,20,true);l.setUint16(6,0x800,true);
    l.setUint16(12,33,true);l.setUint32(14,crc,true);l.setUint32(18,bytes.length,true);
    l.setUint32(22,bytes.length,true);l.setUint16(26,filename.length,true);local.set(filename,30);
    c.setUint32(0,0x02014b50,true);c.setUint16(4,20,true);c.setUint16(6,20,true);c.setUint16(8,0x800,true);
    c.setUint16(14,33,true);c.setUint32(16,crc,true);c.setUint32(20,bytes.length,true);c.setUint32(24,bytes.length,true);
    c.setUint16(28,filename.length,true);c.setUint32(42,offset,true);central.set(filename,46);
    chunks.push(local,bytes);directory.push(central);
    offset+=local.length+bytes.length;directorySize+=central.length;
  }
  const end=new DataView(new ArrayBuffer(22));
  end.setUint32(0,0x06054b50,true);end.setUint16(8,files.length,true);end.setUint16(10,files.length,true);
  end.setUint32(12,directorySize,true);end.setUint32(16,offset,true);
  return new Blob([...chunks,...directory,end.buffer],{type:'application/zip'});
}
