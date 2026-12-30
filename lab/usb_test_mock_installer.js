const assert=require('assert'),fs=require('fs'),vm=require('vm');
const html=fs.readFileSync('../web/NTS1-MkI-LAB-Editor-r6.html','utf8');
class Elem{constructor(){this.value='';this.textContent='';this.children=[];this.disabled=false;this.checked=false;}append(e){this.children.push(e);if(!this.value&&e.value)this.value=e.value;}click(){this.onclick?.();}}
async function scenario(route,version=20){
 let writes=[],ctx;const dom={};const el=id=>dom[id]??=new Elem();let listeners=[];const input={id:'i',name:'NTS-1 digital kit KNOB',state:'connected',open:async()=>{},addEventListener:(e,f)=>listeners.push(f),removeEventListener:(e,f)=>{listeners=listeners.filter(x=>x!==f);}};
 const output={id:'o',name:'NTS-1 digital kit SOUND',state:'connected',open:async()=>{},send(a){
  const b=Array.from(a);writes.push(b);assert.equal(b[5],87);const head=b.slice(0,6);let r;
  function send(v){queueMicrotask(()=>listeners.forEach(f=>f({data:Uint8Array.from([...head,...v,247])})));} 
  if(b[6]===16)send([17,0]);else if(b[6]===2)send([3,1,version]);else if(b[6]===0)send([1,1,0,0,8,0,2]);else if(b[6]===4)send([5,0,0]);else if(b[6]===6||b[6]===8){
   let i=b.slice(7,11).reduce((a,v)=>128*a+v,0);if(i<511)send([5,0]);else{for(let p of [4,8,12,16,32,64,96])send([19,0,p,1,0]);send([5,0]);}
  }else throw Error('Unexpected request');
 }};
 const original=fs.readFileSync('../main-120.vsb');el('original').files=[{arrayBuffer:async()=>original.buffer.slice(original.byteOffset,original.byteOffset+original.byteLength)}];
 ctx={console,setTimeout:(fn,ms)=>setTimeout(fn,ms<=20?0:ms),clearTimeout,Date,Uint8Array,DataView,Array,Number,String,Promise,btoa,atob,Blob,URL,crypto:require('crypto').webcrypto,confirm:()=>true,window:{addEventListener:()=>{}},document:{hidden:false,getElementById:el,createElement:()=>new Elem()},navigator:{requestMIDIAccess:async()=>({sysexEnabled:true,inputs:new Map([['i',input]]),outputs:new Map([['o',output]])})}};
 vm.createContext(ctx);for(const m of html.matchAll(/<script(?: [^>]*)?>([\s\S]*?)<\/script>/g))if(!m[0].includes('data-part="app"'))vm.runInContext(m[1],ctx);
 // Construct correct Uint8Array in VM from array buffer.
 await el('original').onchange();assert.match(el('status').textContent,/Patch verificata/);
 await el('midi').onclick();await el('probe').onclick();
 if(version!==20){assert(el('write').disabled);assert(!writes.some(x=>x[6]===4));return;}
 assert.match(el('probeStatus').textContent,/profilo update verificato/);
 el('route').value=route;el('route').onchange();el('consent').checked=true;el('consent').onchange();assert(!el('write').disabled);
 await el('write').onclick();assert.match(el('writeStatus').textContent,/Bootloader ha confermato/);
 assert.equal(writes.filter(x=>x[6]===4).length,1);assert.equal(writes.filter(x=>[6,8].includes(x[6])).length,512);assert(el('write').disabled);
}
(async()=>{await scenario('lab');await scenario('stock');await scenario('lab',10);console.log('PASS r6 mock UI: 512-block installation and recovery, wrong 1.10 blocked before start, single session lock');})().catch(e=>{console.error(e);process.exit(1);})
