// r6 editor in jsdom against a simulated NTS-1 mkI (Korg logue SysEx + LAB MK1 v1).
const assert=require('assert'),fs=require('fs'),zlib=require('zlib');
const {JSDOM}=require('jsdom');
const html=fs.readFileSync('../web/NTS1-MkI-LAB-Editor-r6.html','utf8');
const crc32=a=>{let c=0xffffffff;for(const b of a){c^=b;for(let i=0;i<8;i++)c=(c>>>1)^((c&1)?0xedb88320:0);}return (c^0xffffffff)>>>0;};
const padPack=b=>{const o=pack(b);while(o.length%8)o.push(0);return o;};
const pack=b=>{const o=[];for(let i=0;i<b.length;i+=7){const q=Array.from(b.slice(i,i+7));o.push(q.reduce((m,x,j)=>m|((x>>7)<<j),0),...q.map(x=>x&127));}return o;};
const unpack=a=>{const o=[];for(let i=0;i<a.length;){const m=a[i++],n=Math.min(7,a.length-i);for(let j=0;j<n;j++)o.push(a[i++]|((m>>j&1)<<7));}return Uint8Array.from(o);};
const le32=x=>[x&255,x>>>8&255,x>>>16&255,x>>>24&255];
const MAGIC={4:'UOSC',1:'UMOD',2:'UDEL',3:'UREV'};
function code(module,size){const c=new Uint8Array(size);c.set(Buffer.from(MAGIC[module]),0);for(let i=4;i<size;i++)c[i]=(i*31)&255;return c;}
// Device image (what 4A carries): 1 KB header, code, 132-byte signature area
function unit(module,name,size=600,plat=3){const c=code(module,size),d=new Uint8Array(1024+size+0x84);d[0]=module;d[1]=plat;d.set(le32(0x00010100),2);d.set(le32(7),6);d.set(le32(9),10);d.set(le32(0x00000100),14);
 d.set(Buffer.from(name).subarray(0,13),18);d.set(le32(0x3fc>0?1:0),32);d[36]=0;d[37]=100;d[38]=0;d.set(Buffer.from('Drive'),39);d.set(le32(size),0x3fc);d.set(c,1024);return d;}
function record(slot,osc){const r=new Uint8Array(112);r.set(Buffer.from('NPS1'),0);r[4]=slot;r[5]=1;const present=2**36-1;r.set(le32(present>>>0),8);r.set(le32(Math.floor(present/2**32)),12);
 for(let i=0;i<36;i++){const v=i===0?osc:100+i;r[16+2*i]=v&255;r[17+2*i]=v>>8;}for(let i=0;i<4;i++)r.set(le32(0x4b000001+i),88+4*i);r.set(le32(crc32(r.slice(0,108))),108);return r;}
// ---------- device ----------
const dev={fmt:'A',units:{4:{},1:{},2:{},3:{}},presets:new Array(32).fill(null),busy:'',dumpWithSlot:false,sent:[],cc:[]};
dev.units[4][2]=unit(4,'WAVES');dev.units[1][0]=unit(1,'CHORAL');dev.presets[0]=record(0,0);dev.presets[5]=record(5,4);dev.presets[31]=record(31,2);
const listeners=[];
function reply(r){queueMicrotask(()=>{for(const f of listeners)f({data:Uint8Array.from(r)});});}
function handle(a){
 a=Array.from(a);dev.sent.push(a);
 if(a[0]>>4===0xb){dev.cc.push(a);return;}
 if(a.join()==='240,66,80,0,2,247')return reply([240,66,80,1,0,2,87,1,0,0,1,0,20,0,247]);
 if(a[1]===66&&a[2]===48&&a[5]===87){const f=a[6],m=a[7],s=a[8],K=[240,66,48,0,1,87];
  if(f===0x19){const u=dev.units[m]?.[s];const h=u&&!(m===4&&s===2)?Array.from(u.slice(0,32)):Array(32).fill(0); /* OSC 3: status that looks empty, like the factory WAVES case */if(dev.fmt==='B'){const st=u?[...le32(u.length),...le32(crc32(u)),...u.slice(0,24)]:Array(32).fill(0);return reply([...K,0x49,...padPack(st),247]);}return reply([...K,0x49,m,s,...pack(h),247]);}
  if(f===0x1a){const u=dev.units[m]?.[s]||new Uint8Array(0);const raw=[...le32(u.length),...le32(u.length?crc32(u):0),...u];return reply([...K,0x4a,...(dev.dumpWithSlot||dev.fmt==='B'?[m,s]:[]),...(dev.fmt==='B'?padPack(raw):pack(raw)),247]);}
  if(f===0x4a){const raw=unpack(a.slice(9,-1));const n=raw[0]|raw[1]<<8|raw[2]<<16|raw[3]<<24,c=(raw[4]|raw[5]<<8|raw[6]<<16|raw[7]<<24)>>>0,p=raw.slice(8);
   if(n!==p.length)return reply([...K,0x27,247]);if(crc32(p)!==c)return reply([...K,0x28,247]);if((p[0]&0x7f)!==m)return reply([...K,0x2c,247]);dev.units[m][s]=p;return reply([...K,0x23,247]);}
  if(f===0x1b){delete dev.units[m][s];return reply([...K,0x23,247]);}
  throw Error('unexpected korg '+f);}
 if(a[1]===0x7d&&a[2]===0x4d&&a[3]===0x4b&&a[4]===0x31&&a[5]===1){const op=a[6],s=a[7],H=[240,0x7d,0x4d,0x4b,0x31,0x41,op];
  if(op===0)return reply([...H,0,1,6,32,112,247]);
  if(s>31)return reply([...H,5,s&127,247]);
  if(op===1){const r=dev.presets[s];return reply(r?[...H,0,s,...pack(r),247]:[...H,1,s,247]);}
  if(dev.busy)return reply([...H,2,s,...Buffer.from(dev.busy),247]);
  if(op===2){const r=unpack(a.slice(8,-1));if(r.length!==112||r[4]!==s||crc32(r.slice(0,108))!==(r[108]|r[109]<<8|r[110]<<16|r[111]<<24)>>>0)return reply([...H,4,s,247]);dev.presets[s]=r;return reply([...H,0,s,247]);}
  if(op===3){dev.presets[s]=null;return reply([...H,0,s,247]);}
 }
 throw Error('unexpected '+a.slice(0,8));
}
const input={id:'in',name:'NTS-1 digital kit KNOB',state:'connected',set onmidimessage(f){listeners.length=0;if(f)listeners.push(f);},open:async()=>{},addEventListener(){},removeEventListener(){}};
const output={id:'out',name:'NTS-1 digital kit SOUND',state:'connected',send:handle,open:async()=>{}};
// ---------- page ----------
const saved=[];
const {window}=new JSDOM(html,{runScripts:'dangerously',pretendToBeVisual:true,beforeParse(w){
 w.confirm=()=>true;w.navigator.requestMIDIAccess=async()=>({sysexEnabled:true,inputs:new Map([['in',input]]),outputs:new Map([['out',output]])});
 w.URL.createObjectURL=b=>{saved.push(b);return 'blob:x';};w.URL.revokeObjectURL=()=>{};
 w.HTMLAnchorElement.prototype.click=function(){saved.at(-1).name=this.download;};
 w.DecompressionStream=DecompressionStream;w.Response=Response;w.TextDecoder=TextDecoder;w.TextEncoder=TextEncoder;
 w.Element.prototype.setPointerCapture=()=>{};w.Element.prototype.hasPointerCapture=()=>false;}});
const $=id=>window.document.getElementById(id);
const settle=async(ms=0)=>{for(let i=0;i<60;i++)await new Promise(r=>setTimeout(r,ms));};
const until=async(f,what)=>{for(let i=0;i<4000;i++){if(f())return;await new Promise(r=>setTimeout(r,1));}throw Error('timeout: '+what);};
function setFile(id,name,bytes){const f={name,size:bytes.length,arrayBuffer:async()=>bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.byteLength),text:async()=>Buffer.from(bytes).toString()};
 Object.defineProperty($(id),'files',{value:[f],configurable:true});$(id).onchange();}
const blobBytes=b=>new Promise((ok,no)=>{const r=new window.FileReader();r.onload=()=>ok(new Uint8Array(r.result));r.onerror=no;r.readAsArrayBuffer(b);});
(async()=>{
 $('cConnect').click();await until(()=>/LAB r6/.test($('cStatus').textContent),'connect');
 assert.match($('cStatus').textContent,/sistema 1\.20 · canale 1/);
 // Editor: type select sends a CC at the center of its step
 const oscSel=window.document.querySelector('select[data-cc="53"]');oscSel.value='2';oscSel.onchange();
 assert.deepEqual(dev.cc.at(-1),[0xb0,53,Math.floor((2*128+64)/4)]);
 // Units inventory
 $('uScan').click();await until(()=>/48 posizioni/.test($('uInfo').textContent),'scan');
 const slots=[...$('uGrid').querySelectorAll('.slot span')].map(x=>x.textContent);assert.equal(slots.length,48);assert.equal(slots[2],'WAVES');assert.equal(slots[16],'CHORAL');assert.equal(slots[0],'Libero');
 assert.ok([...oscSel.options].some(o=>/U3 WAVES/.test(o.textContent))||[...window.document.querySelector('select[data-cc="53"]').options].some(o=>/U3 WAVES/.test(o.textContent)));
 // Load a deflated .ntkdigunit into OSC 5
 // macOS-style archive: folder entry, data descriptors (sizes only in the central directory), __MACOSX junk
 const pay=code(4,30000),man=Buffer.from(JSON.stringify({header:{platform:'nutekt-digital',module:'osc',api:'1.1-0',dev_id:7,prg_id:9,version:'0.1-0',name:'MARIOWAVE',num_param:1,params:[['Drive',0,100,'%']]}}));
 const loc=[],cen=[];let off=0;
 const add=(name,data,deflate)=>{const d=deflate?zlib.deflateRawSync(data):data,n=Buffer.from(name),flag=deflate?8:0,meth=deflate?8:0;
  const h=Buffer.alloc(30);h.writeUInt32LE(0x04034b50,0);h.writeUInt16LE(20,4);h.writeUInt16LE(flag,6);h.writeUInt16LE(meth,8);h.writeUInt16LE(n.length,26);
  const dd=Buffer.alloc(16);dd.writeUInt32LE(0x08074b50,0);dd.writeUInt32LE(crc32(data),4);dd.writeUInt32LE(d.length,8);dd.writeUInt32LE(data.length,12);
  const c=Buffer.alloc(46);c.writeUInt32LE(0x02014b50,0);c.writeUInt16LE(20,4);c.writeUInt16LE(20,6);c.writeUInt16LE(flag,8);c.writeUInt16LE(meth,10);c.writeUInt32LE(crc32(data),16);c.writeUInt32LE(d.length,20);c.writeUInt32LE(data.length,24);c.writeUInt16LE(n.length,28);c.writeUInt32LE(off,42);
  const part=Buffer.concat([h,n,d,deflate?dd:Buffer.alloc(0)]);loc.push(part);cen.push(Buffer.concat([c,n]));off+=part.length;};
 add('mariowave/',Buffer.alloc(0),false);add('mariowave/manifest.json',man,true);add('mariowave/payload.bin',Buffer.from(pay),true);add('__MACOSX/mariowave/._payload.bin',Buffer.from('junk'),false);
 const cd=Buffer.concat(cen),end=Buffer.alloc(22);end.writeUInt32LE(0x06054b50,0);end.writeUInt16LE(cen.length,8);end.writeUInt16LE(cen.length,10);end.writeUInt32LE(cd.length,12);end.writeUInt32LE(off,16);
 const zip=new Uint8Array(Buffer.concat([...loc,cd,end]));
 $('uGrid').querySelectorAll('.slot')[4].click();setFile('uFile','mariowave.ntkdigunit',zip);await until(()=>/MARIOWAVE/.test($('uInfo').textContent),'file '+$('uInfo').textContent);
 assert.equal($('uSend').disabled,false);$('uSend').click();await until(()=>/Caricata: MARIOWAVE/.test($('uInfo').textContent),'upload '+$('uInfo').textContent);
 const img=dev.units[4][4];assert.equal(img.length,1024+30000+0x84);assert.deepEqual([img[0],img[1]],[4,3]);assert.equal(Buffer.from(img.slice(18,27)).toString(),'MARIOWAVE');
 assert.deepEqual(Array.from(img.slice(1024,1024+30000)),Array.from(pay));assert.equal(img[0x3fc]|img[0x3fd]<<8,30000&0xffff);assert.deepEqual(Array.from(img.slice(36,44)),[0,100,0,...Buffer.from('Drive')]);
 // Wrong module file: send stays off on a MOD slot
 $('uGrid').querySelectorAll('.slot')[18].click();assert.equal($('uSend').disabled,true);
 // Export OSC 3 (dump with and without slot bytes)
 for(const withSlot of [false,true]){dev.dumpWithSlot=withSlot;$('uGrid').querySelectorAll('.slot')[2].click();$('uExport').click();await until(()=>/Esportata: WAVES/.test($('uInfo').textContent),'export');
  const z=await blobBytes(saved.at(-1));assert.equal(saved.at(-1).name,'WAVES.ntkdigunit');const files=await window.MK1.unzip(z.buffer);const u=dev.units[4][2];assert.deepEqual(Array.from(files['WAVES/payload.bin']),Array.from(u.slice(1024,1024+600)));const mh=JSON.parse(Buffer.from(files['WAVES/manifest.json'])).header;assert.equal(mh.module,'osc');assert.equal(mh.platform,'nutekt-digital');assert.deepEqual(mh.params,[['Drive',0,100,'%']]);$('uInfo').textContent='';}
 // Re-import the exported (stored) zip
 const exported=await blobBytes(saved.at(-1));const back=await window.MK1.readUnitFile('x.ntkdigunit',exported.buffer);assert.equal(back.info.name,'WAVES');
 assert.deepEqual(Array.from(back.data),Array.from(dev.units[4][2]));
 // A real prologue unit (Filanda) is accepted for the OSC column; drag & drop on OSC 7 places it there
 const fil=new Uint8Array(fs.readFileSync('/home/claude/editor-lab/logue-suite/filanda-prologue/0.1.0/Filanda.prlgunit'));
 const drop=(el,name,bytes)=>{const ev=new window.Event('drop',{bubbles:true,cancelable:true});ev.dataTransfer={types:['Files'],files:[{name,size:bytes.length,arrayBuffer:async()=>bytes.buffer.slice(bytes.byteOffset,bytes.byteOffset+bytes.byteLength),text:async()=>Buffer.from(bytes).toString()}]};el.dispatchEvent(ev);};
 drop($('uGrid').querySelectorAll('.slot')[6],'Filanda.prlgunit',fil);await until(()=>/FILANDA/.test($('uInfo').textContent),'drop '+$('uInfo').textContent);
 assert.match($('uInfo').textContent,/OSC 7: libero · file: FILANDA \(OSC · prologue/);$('uSend').click();await until(()=>/Caricata: FILANDA/.test($('uInfo').textContent),'filanda '+$('uInfo').textContent);
 assert.deepEqual([dev.units[4][6][0],dev.units[4][6][1]],[4,1]);
 // Dropped anywhere in the page (here on a REVERB slot) a MOD unit goes to the first free MOD slot
 const modzip=await blobBytes(window.MK1.zip([['m/manifest.json',Buffer.from(JSON.stringify({header:{platform:'minilogue-xd',module:'modfx',api:'1.1-0',dev_id:0,prg_id:1,version:'1.0-0',name:'WOBBLE',num_param:0,params:[]}}))],['m/payload.bin',code(1,800)]]));
 drop($('uGrid').querySelectorAll('.slot')[40],'wobble.mnlgxdunit',modzip);await until(()=>/WOBBLE/.test($('uInfo').textContent),'drop mod');
 assert.match($('uInfo').textContent,/^MOD 2: libero .*va in MOD/);
 // Wrong code for the declared module, and an mkII unit, are refused
 const badz=await blobBytes(window.MK1.zip([['b/manifest.json',Buffer.from(JSON.stringify({header:{platform:'nutekt-digital',module:'osc',api:'1.1-0',version:'1.0-0',name:'X',params:[]}}))],['b/payload.bin',code(2,100)]]));
 drop($('tab-lib'),'x.ntkdigunit',badz);await until(()=>/File non valido: payload.bin non è un OSC \(UDEL\)/.test($('uInfo').textContent),'bad module');
 setFile('uFile','x.nts1mkiiunit',new Uint8Array([0x7f,0x45,0x4c,0x46,1,2,3,4]));await until(()=>/mkII/.test($('uInfo').textContent),'mkII');
 // Presets
 $('pRead').click();await until(()=>/3 preset salvati, 29 slot vuoti/.test($('pInfo').textContent),'presets');
 assert.equal($('pGrid').querySelectorAll('.slot span')[5].textContent,'OSC utente 1');
 // Full backup, then wipe, then restore
 $('bFull').click();await until(()=>/Backup salvato e verificato/.test($('bInfo').textContent),'backup '+$('bInfo').textContent);
 const json=Buffer.from(await blobBytes(saved.at(-1)));const data=JSON.parse(json);assert.equal(data.presets.filter(p=>p.status==='ok').length,3);assert.equal(data.units.filter(u=>u.payload).length,4);
 const before=dev.presets.map(r=>r&&Array.from(r)),units=JSON.stringify(Object.fromEntries(Object.entries(dev.units).map(([k,v])=>[k,Object.fromEntries(Object.entries(v).map(([s,p])=>[s,Array.from(p)]))])));
 dev.presets=new Array(32).fill(null);dev.presets[9]=record(9,1);delete dev.units[4][2];
 setFile('bFile','b.json',new Uint8Array(json));await until(()=>/3 preset, 4 unità/.test($('bInfo').textContent),'load backup '+$('bInfo').textContent);
 $('bEmpty').checked=true;$('bRestoreP').click();await until(()=>/Ripristino verificato/.test($('bInfo').textContent),'restore '+$('bInfo').textContent);
 assert.deepEqual(dev.presets.map(r=>r&&Array.from(r)),before);
 $('bRestoreU').click();await until(()=>/Unità ripristinate: 4/.test($('bInfo').textContent),'units '+$('bInfo').textContent);
 assert.equal(JSON.stringify(Object.fromEntries(Object.entries(dev.units).map(([k,v])=>[k,Object.fromEntries(Object.entries(v).map(([s,p])=>[s,Array.from(p)]))]))),units);
 // Busy synth: write refused with reason, nothing changed
 dev.busy='NOTE';$('pGrid').querySelectorAll('.slot')[0].click();$('pClear').click();await until(()=>/Non svuotato/.test($('pInfo').textContent),'busy');assert.match($('pInfo').textContent,/NOTE/);assert.ok(dev.presets[0]);dev.busy='';
 // A damaged backup is refused before anything is sent
 const bad=JSON.parse(json);bad.presets[0].record=Buffer.from(Buffer.from(bad.presets[0].record,'base64').map((x,i)=>i===20?x^1:x)).toString('base64');
 setFile('bFile','bad.json',new Uint8Array(Buffer.from(JSON.stringify(bad))));await until(()=>/File non valido/.test($('bInfo').textContent),'bad backup');assert.equal($('bRestoreP').disabled,true);
 // Other answer layouts (status = size/CRC + header start without slot bytes, padded 7-bit dumps)
 dev.fmt='B';$('uScan').click();await until(()=>/48 posizioni/.test($('uInfo').textContent)&&!$('uScan').disabled,'scan B');
 const sb=[...$('uGrid').querySelectorAll('.slot span')].map(x=>x.textContent);assert.equal(sb[2],'WAVES');assert.equal(sb[4],'MARIOWAVE');assert.equal(sb[6],'FILANDA');assert.equal(sb[16],'CHORAL');assert.equal(sb[0],'Libero');
 assert.ok([...window.document.querySelector('select[data-cc="53"]').options].some(o=>o.textContent==='U3 WAVES'));
 dev.fmt='A';
 // Only whitelisted messages were ever sent
 assert.ok(dev.sent.every(a=>a[0]>>4===0xb||(a[1]===66&&[0x19,0x1a,0x4a,0x1b].includes(a[6]))||a[1]===0x7d||a[2]===80));
 console.log('PASS r6 editor: identify, status cross-checked with slot data, + LAB r6, CC types, 48-slot inventory, .ntkdigunit deflate upload/export/reimport, preset read, full backup, verified restore of presets and units, busy gate, damaged backup refused');
 window.close();process.exit(0);
})().catch(e=>{console.error(e);process.exit(1);});
