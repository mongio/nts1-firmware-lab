from pathlib import Path
import re, json
"""Build offline HTML patch generator (no Korg firmware included)."""
from pathlib import Path
import base64, json, hashlib
old=Path('../main-120.vsb').read_bytes();new=Path('M120-Preset-OFFLINE-CANDIDATE.vsb').read_bytes()
runs=[];i=0
while i<len(old):
 if old[i]==new[i]:i+=1;continue
 j=i+1
 while j<len(old) and old[j]!=new[j]:j+=1
 runs.append([i,base64.b64encode(new[i:j]).decode()]);i=j
# Merge adjacent runs separated by only a few unchanged bytes to keep JSON small,
# except Korg bytes outside allocated patch range are never embedded.
s=int('58000',16)+256;e=int('5c000',16)+256
others=[r for r in runs if not s<=r[0]<e]
patchruns=[r for r in runs if s<=r[0]<e]
end=max(off+len(base64.b64decode(v)) for off,v in patchruns)
# Every byte in this region was verified 0xff in stock.
assert all(x==255 for x in old[s:end])
patches=others+[[s,base64.b64encode(new[s:end]).decode()]]
assert len(patches)==4 or len(patches)>=4
manifest={'sourceSha':hashlib.sha256(old).hexdigest(),'targetSha':hashlib.sha256(new).hexdigest(),'size':len(old),'patches':patches}
s=Path('base-r4.html').read_text()
s=re.sub(r'MANIFEST=({.*?});','MANIFEST='+json.dumps(manifest,separators=(',',':'))+';',s)
s=s.replace('Preset LAB – Installer USB','Preset LAB 3 · Installer r5').replace('LAB 2','LAB 3').replace('LAB2-M120','LAB3-r5-M120').replace('Installer r4','Installer r5').replace('Genera VSB LAB','Scarica VSB LAB 3 (facoltativo)').replace('Installa Preset LAB M1.20','Installa LAB 3 r5 · M1.20').replace('INSTALLARE Preset LAB','INSTALLARE LAB 3 r5')
s=s.replace('PRE-COLLAUDO HARDWARE','BUILD SPERIMENTALE').replace('Test virtuali di installazione e ripristino superati, non ancora collaudati sul synth.','Installazione e ripristino simulati. La r5 deve ancora essere provata sullo strumento. Un aggiornamento fallito può impedire il normale avvio.')
s=s[:s.index('<div class="card"><h2>Cosa contiene')]+'''<div class="card"><h2>Prova di richiamo · 32 preset</h2>
<p>Avvia normalmente dopo l’aggiornamento. Ferma l’arpeggiatore e rilascia le note. Prova prima il preset già salvato con la r4.</p>
<p><strong>LOAD</strong> · Doppio clic su OSC, scegli LP01–LP32 con TYPE e premi di nuovo OSC. Il suono cambia al rilascio. Il tempo corrente resta invariato.</p>
<p><strong>SAVE</strong> · Doppio clic su FILTER, scegli SP01–SP32 con TYPE e premi di nuovo FILTER. Al rilascio il preset viene sovrascritto. EG annulla prima della conferma. Attendi la fine dell’operazione.</p>
<p>Le conferme SAVE e LOAD durano un secondo. Per la prova cambia il timbro con SHAPE, richiama lo stesso slot e controlla che torni il suono salvato. Il formato dei banchi resta quello della r4.</p>
<details><summary>Messaggi sul display</summary><p>EMPT indica uno slot vuoto. NOTE segnala note attive o arpeggiatore. WAIT può indicare un’unità Logue diversa o uno stato instabile. P-xx identifica il parametro che il synth non ha confermato. L-IO e S-IO segnalano problemi di accesso alla memoria. L-CK e S-CK indicano dati o valori non validi. In caso di errore annota codice e slot. Evita cancellazioni o salvataggi ripetuti.</p></details></div>
''' +s[s.index('<p>Il generatore convalida'):]
s=s.replace('<p>Il generatore convalida','<div class="card"><p>Il generatore convalida').replace('profilo USB 1 KiB','profilo USB 1 KiB').replace('consenti SysEx.', 'consenti SysEx. Attendi DONE sul display prima di riavviare.').replace('una prima scrittura non collaudata su hardware','una build sperimentale').replace('Prima prova hardware.','Build sperimentale.')
s=s.replace('</style>','body{line-height:1.5}button,select,input{box-sizing:border-box;max-width:100%}select{font:inherit;background:#182125;color:#ecf2f4;border:1px solid #647581;padding:9px;border-radius:6px}button:enabled,summary{cursor:pointer}summary{color:#8ed6ff}h2{font-size:21px;margin-top:0}button:enabled:hover{background:#215e68}#write:enabled{background:#8c3626}#writeStatus,#probeStatus{font-weight:bold}pre:empty{display:none}</style>')
s=s.replace('Cambia il timbro con SHAPE','Cambia il timbro con la manopola A in OSC').replace('cambia il timbro con SHAPE','cambia il timbro con la manopola A in OSC')
s=s.replace('Ho verificato il modello, ho il file originale e il backup dei Logue, ho l’autorizzazione del proprietario, accetto i rischi di una build sperimentale.',"Ho verificato il modello e accetto i rischi di una build sperimentale.")
s=s.replace("Ho verificato il modello, ho il file originale e il backup dei Logue, ho l'autorizzazione del proprietario, accetto i rischi di una build sperimentale.","Ho verificato il modello, sono autorizzato a procedere e accetto i rischi di una build sperimentale.")
s=s.replace('Non scollegare durante la scrittura.', 'Non scollegare durante la scrittura. Se hai unità Logue che vuoi conservare, fanne prima una copia.')
Path('NTS1-MkI-Presets-LAB3-Installer-r5.html').write_text(s)
