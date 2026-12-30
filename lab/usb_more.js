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

 const dev={sysexEnabled:true,inputs:new Map(),outputs:new Map()};
 ctx.navigator.requestMIDIAccess=async()=>dev;
 await el('midi').onclick();assert.match(el('portStatus').textContent,/0 ingressi/);assert(el('probe').disabled);
 input.name='USB Device';output.name='S.uPd';
 dev.inputs.set('i',input);dev.outputs.set('o',output);dev.onstatechange();
 assert(el('probe').disabled);
 el('rx').value='i';el('tx').value='o';el('tx').onchange();assert(!el('probe').disabled);assert(el('write').disabled);
 await el('probe').onclick();assert.match(el('probeStatus').textContent,/profilo update verificato/);
 assert.equal(writes.length,3);assert(el('write').disabled);
 dev.outputs.delete('o');dev.onstatechange();assert(el('probe').disabled);
 input.name='NTS-1 1';output.name='NTS-1 1';dev.outputs.set('o',output);dev.inputs.set('i2',{...input,id:'i2',name:'NTS-1 2'});dev.outputs.set('o2',{...output,id:'o2',name:'NTS-1 2'});
 el('rx').value=el('tx').value='';dev.onstatechange();assert(el('probe').disabled);
 el('rx').value='i2';el('tx').value='o2';el('rx').onchange();assert(!el('probe').disabled);await el('probe').onclick();assert.match(el('probeStatus').textContent,/profilo update verificato/);
 ctx.navigator.requestMIDIAccess=async()=>{throw {name:'NotAllowedError',message:'Denied'}};await el('midi').onclick();assert(el('probe').disabled);assert(el('write').disabled);assert.match(el('portStatus').textContent,/bloccato/);
 console.log('PASS r6 MIDI empty, manual pair, multiple devices, unplug, permission denied, read-only identification');
}
scenario('lab').catch(e=>{console.error(e);process.exit(1)});
