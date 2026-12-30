const fs=require('fs'),vm=require('vm'),assert=require('assert');globalThis.crypto=require('crypto').webcrypto;
const s=fs.readFileSync('../web/NTS1-MkI-Presets-LAB3-Installer-r5b.html','utf8');
for(const id of ['data','core','wire'])vm.runInThisContext(s.match(new RegExp('<script id="'+id+'">([\\s\\S]*?)<\\/script>'))[1]);
(async()=>{let b=Uint8Array.from(fs.readFileSync('../main-120.vsb'));const expected=fs.readFileSync('M120-Preset-OFFLINE-CANDIDATE.vsb');const a=await generate(b);assert.deepEqual(Buffer.from(a),expected);assert.deepEqual(Array.from(initFrame()),[240,66,35,0,1,87,4,0,0,0,0,0,0,0,32,0,0,65,20,0,0,8,0,247]);for(let i=0;i<512;i++){let p=a.slice(256+i*1024,256+(i+1)*1024);verifyFrame(frame(p,i),i,p);}
 for(let i=0;i<expectedProgress.length;i++)assert(checkProgress(pkt(19,0,expectedProgress[i],1,0),i));assert(!checkProgress(pkt(19,0,32,1,0),0));
 for(const m of s.matchAll(/<script(?: [^>]*)?>([\s\S]*?)<\/script>/g))new vm.Script(m[1]);
 console.log('PASS installer: exact VSB, all 512 frames, forced M1.20 start, mkI progress, all JS syntax');
})().catch(e=>{console.error(e);process.exit(1);});
