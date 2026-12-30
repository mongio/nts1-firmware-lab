const fs=require('fs'),vm=require('vm'),assert=require('assert');const h=fs.readFileSync('../web/NTS1-MkI-Librarian-LAB.html','utf8');const s=h.match(/<script id="protocol">([\s\S]*?)<\/script>/)[1];vm.runInThisContext(s);
assert.deepEqual(readRequest(0,0x19,4,0),[240,66,48,0,1,87,25,4,0,247]);assert.throws(()=>readRequest(0,0x1b,4,0));assert.throws(()=>readRequest(0,0x1a,3,8));assert.throws(()=>readRequest(16,0x17));
const identity=[240,66,80,1,0,2,87,1,0,0,1,0,20,0,247];assert.equal(identify(identity,2).version,'1.20');identity[6]=0x73;assert.equal(identify(identity,2),null);
function pack(b){let o=[];for(let i=0;i<b.length;i+=7){let q=b.slice(i,i+7);o.push(q.reduce((m,x,j)=>m|((x>>7)<<j),0),...q.map(x=>x&127));}return o;}
let data=[128,255,1,4,0,128,255,1,8,7];assert.deepEqual(Array.from(unpack(pack(data))),data);
assert.equal(crc32(Buffer.from('123456789')),0xcbf43926);
let hdr=Array(32).fill(0);hdr[0]=1;hdr[1]=4;hdr[18]=65;let a=[240,66,48,0,1,87,0x49,4,0,...pack(hdr),247];assert.equal(statusData(a,4,0).name,'A');assert.throws(()=>statusData(a,4,1));
let b=Buffer.alloc(8+data.length);b.writeUInt32LE(data.length,0);b.writeUInt32LE(crc32(data),4);Buffer.from(data).copy(b,8);
a=[240,66,48,0,1,87,0x4a,...pack(Array.from(b)),247];assert.equal(binaryData(a).size,data.length);a[10]^=1;assert.throws(()=>binaryData(a));
for(const code of h.matchAll(/<script(?: [^>]*)?>([\s\S]*?)<\/script>/g))new vm.Script(code[1]);
console.log('PASS: read-only whitelist, mkI identity, packing, slot ID, CRC, syntax');
