function group(isIn){return io?[...(isIn?io.inputs:io.outputs).values()].filter(p=>p.state==='connected'):[];}
const labelPort=p=>[p.name||'Porta senza nome',p.manufacturer].filter(Boolean).join(' · ');
const nts=p=>/nts[\s_\-‐‑–]*1(?!\d)/i.test(labelPort(p))&&!/mk[\s_-]*(?:ii|2)/i.test(labelPort(p));
function pair(){
 const r=group(true).find(p=>p.id===el('rx').value),t=group(false).find(p=>p.id===el('tx').value);
 return r&&t?{r,t}:null;
}
function samePair(p){const q=pair();return p&&q&&q.r===p.r&&q.t===p.t;}
function revoke(){verified=null;el('consent').checked=false;el('probeStatus').textContent='Verifica USB richiesta.';}
function ui(){let p=pair(),ok=!busy&&!locked&&!!ready&&!!p&&samePair(verified)&&!!el('route').value;el('midi').disabled=busy||locked;el('rx').disabled=el('tx').disabled=busy||locked;el('probe').disabled=busy||locked||!p;el('original').disabled=busy||locked;el('generate').disabled=!ready||busy||locked;el('route').disabled=busy||locked;el('consent').disabled=!ok;el('write').disabled=!ok||!el('consent').checked;}
function advise(){
 const n=group(true).length,m=group(false).length;
 el('portStatus').textContent='MIDI SysEx attivo · '+n+' ingressi · '+m+' uscite';
 el('portAdvice').textContent=!n||!m?'Manca almeno una direzione MIDI. Se il display indica S.uPd, chiudi gli altri programmi MIDI e verifica se il Korg compare in Studio MIDI sul Mac. Poi aggiorna le porte.': pair()?'Controlla che entrambe le porte appartengano al mkI in S.uPd. Premi Verifica USB.':'Scegli solo le porte del mkI in S.uPd. Se i nomi sono ambigui, esporta il log prima di procedere.';
}
function refresh(){
 revoke();
 for(const id of ['rx','tx']){
  const sel=el(id),old=sel.value,ports=group(id==='rx'),matches=ports.filter(nts);
  sel.textContent='';
  const blank=document.createElement('option');blank.value='';blank.textContent=ports.length?'Seleziona…':'Nessuna porta';sel.append(blank);
  ports.forEach((p,i)=>{const o=document.createElement('option');o.value=p.id;o.textContent=(i+1)+' · '+labelPort(p);sel.append(o);});
  sel.value=old&&ports.some(p=>p.id===old)?old:matches.length===1?matches[0].id:'';
  log((id==='rx'?'IN':'OUT')+' MIDI ('+ports.length+') '+ports.map((p,i)=>(i+1)+' '+labelPort(p)).join(' | '));
 }
 advise();ui();
}
function changed(ev){
 if(active&&(!samePair(active)||(ev?.port?.state==='disconnected'&&[active.r,active.t].includes(ev.port)))){
  fatal='Connessione USB cambiata';pending?.reject(Error(fatal));
 }
 if(busy||locked)return;
 if(verified&&samePair(verified)&&ev?.port?.state==='connected'&&[verified.r,verified.t].includes(ev.port))return;
 refresh();
}
el('midi').onclick=async()=>{
 if(busy||locked)return;
 busy=true;revoke();ui();
 if(io)io.onstatechange=null;
 io=null;
 for(const id of ['rx','tx'])el(id).textContent='';
 el('portStatus').textContent='Richiesta di accesso MIDI e SysEx in corso…';
 el('portAdvice').textContent='Se Chrome chiede il permesso MIDI, consenti anche SysEx.';
 try{
  if(!navigator.requestMIDIAccess)throw Error('Web MIDI non disponibile. Scarica il file e aprilo direttamente in Chrome o Edge sul computer.');
  const access=await navigator.requestMIDIAccess({sysex:true});
  if(access.sysexEnabled!==true)throw Error('SysEx negato. Consenti MIDI con SysEx nelle autorizzazioni della pagina e riaprila.');
  io=access;io.onstatechange=changed;log('Accesso MIDI e SysEx consentito');refresh();
 }catch(e){
  const msg=e.name==='NotAllowedError'||e.name==='SecurityError'?'Accesso MIDI o SysEx bloccato. Controlla le autorizzazioni di Chrome per questa pagina.':e.message;
  el('portStatus').textContent=msg;el('portAdvice').textContent='';el('probeStatus').textContent='Nessuna scrittura.';log((e.name||'Errore')+' '+msg+' '+e.message);
 }finally{busy=false;ui();}
};
el('rx').onchange=el('tx').onchange=()=>{revoke();if(io)advise();ui();};el('route').onchange=()=>{el('consent').checked=false;ui();};el('consent').onchange=ui;
