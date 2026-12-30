"""Build the r6 editor (Editor MIDI, Librarian, Installer USB) without Korg firmware inside.
Installer scripts 'data', 'core' and 'wire' are the r5b ones; only the manifest changes."""
from pathlib import Path
import base64, hashlib, json, re
old=Path('../main-120.vsb').read_bytes();new=Path('M120-Preset-OFFLINE-CANDIDATE.vsb').read_bytes()
runs=[];i=0
while i<len(old):
 if old[i]==new[i]:i+=1;continue
 j=i+1
 while j<len(old) and old[j]!=new[j]:j+=1
 runs.append([i,base64.b64encode(new[i:j]).decode()]);i=j
s0=0x58000+256;e0=0x5c000+256
others=[r for r in runs if not s0<=r[0]<e0];patch=[r for r in runs if s0<=r[0]<e0]
end=max(o+len(base64.b64decode(v)) for o,v in patch)
assert all(x==255 for x in old[s0:end])
patches=others+[[s0,base64.b64encode(new[s0:end]).decode()]]
assert all(not (0x20000+256>o) for o,_ in patches)
manifest={'sourceSha':hashlib.sha256(old).hexdigest(),'targetSha':hashlib.sha256(new).hexdigest(),'size':len(old),'patches':patches}
src=Path('installer-base-r5b.html').read_text()
inst=src[src.index('<p><a href="#usb">'):src.index('</html>')]
inst=re.sub(r'MANIFEST=({.*?});','MANIFEST='+json.dumps(manifest,separators=(',',':'))+';',inst)
rep=[
 ('Scarica VSB LAB 3 (facoltativo)','Scarica VSB r7.5 (facoltativo)'),
 ('NTS1-MkI-Presets-LAB3-r5-M120.vsb','NTS1-MkI-LAB-r7.5-M120.vsb'),
 ('Installa LAB 3 r5 · M1.20','Installa LAB r7.5 · M1.20'),
 ('INSTALLARE LAB 3 r5','INSTALLARE LAB r7.5'),
 ('NTS1-mkI-USB-r5b-log.txt','NTS1-mkI-USB-r7-log.txt'),
 ('Il ripristino reale non è ancora collaudato.','Il ritorno al firmware Korg è provato in emulazione.'),
 ("L'installer non carica Logue o preset individuali.","Unità logue e preset si gestiscono nel Librarian, in accensione normale."),
]
for a,b in rep:
 assert a in inst,a;inst=inst.replace(a,b)
a=inst.index('<div class="card"><h2>Prova di richiamo');b=inst.index('<div class="card"><p>Il generatore convalida')
inst=inst[:a]+'''<div class="card"><h2>Dopo l’installazione</h2>
<p>Questo editor installa la <strong>r7.5</strong> (SHA-256 '''+manifest['targetSha'][:12]+'''…). Dopo il riavvio, Connetti MIDI deve mostrare «firmware LAB r7.5».</p>
<p>Riavvia normalmente. Ferma l’arpeggiatore e rilascia le note.</p>
<p><strong>LOAD</strong> · Doppio clic su OSC, scegli LP01–LP32 con TYPE e premi di nuovo OSC. Il display torna alla pagina aperta con i valori del preset.</p>
<p><strong>SAVE</strong> · Doppio clic su FILTER, scegli SP01–SP32 con TYPE e premi di nuovo FILTER. EG annulla prima della conferma.</p>
<p><strong>HOLD</strong> · Doppio clic su EG, oppure EG tenuto e TYPE indietro di un passo come su MTXT-1: compare HOLD e le note restano suonate anche quando lasci i tasti (con l’arpeggiatore fa da latch). Una nota nuova prende il posto di quella tenuta. Lo stesso gesto di nuovo: compare HOFF e le note si fermano. La pressione lunga di EG resta quella Korg per il tremolo. Per SAVE e LOAD esci prima da HOLD.</p>
<p>I preset salvati con r4, r5 e r6 restano validi. Il firmware si riprende da un salvataggio interrotto e risponde al Librarian per il backup dei preset e la lettura delle unità.</p>
<details><summary>Messaggi sul display</summary><p>SAVE e LOAD confermano. EMPT indica uno slot vuoto. NOTE segnala note attive o arpeggiatore. WAIT può indicare un’unità logue diversa da quella del salvataggio. P-xx identifica il parametro che il synth non ha confermato. L-IO e S-IO segnalano problemi di accesso alla memoria. L-CK e S-CK indicano dati estranei o non validi nella zona preset: in quel caso il firmware non scrive nulla.</p></details></div>
'''+inst[b:]
tpl=Path('editor-template.html').read_text()
out=tpl.replace('<!--INSTALLER-->',inst)
Path('NTS1-MkI-LAB-Editor-r7.html').write_text(out)
for tag in ['core','wire']:
 part=lambda text:text.split('<script id="'+tag+'">')[1].split('</script>')[0]
 assert part(out)==part(src)
print('editor',len(out),'bytes · target',manifest['targetSha'])
