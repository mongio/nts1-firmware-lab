from pathlib import Path
src=Path('NTS1-MkI-Presets-LAB3-Installer-r5.html')
s=src.read_text().replace('Installer r5','Installer r5b').replace('Preset LAB 3</h1>','Preset LAB 3 · USB r5b</h1>')
s=s[:s.index('function group(')]+Path('midi5b.js').read_text()+s[s.index('const oldChange='):]
s=s.replace('async function connect(p){active=p;',"""async function connect(p){log('Coppia scelta · IN '+labelPort(p.r)+' / OUT '+labelPort(p.t));active=p;""")
s=s.replace('finally{disconnect();busy=false;ui();}',"""finally{disconnect();busy=false;if(!samePair(p))refresh();ui();}""")
s=s.replace('locked=writing=true;', 'guard(p);locked=writing=true;')
s=s.replace('id="midi">Abilita MIDI / aggiorna porte</button> <label>Ingresso <select id="rx"></select></label> <label>Uscita <select id="tx"></select></label>', '''id="midi">Abilita MIDI / aggiorna porte</button>
<p role="status" id="portStatus">MIDI da abilitare</p><p id="portAdvice">Il rilevamento elenca tutte le porte visibili al browser e non invia messaggi. Seleziona unicamente quelle dello strumento in aggiornamento.</p>
<div class="ports"><label>Ingresso MIDI<select id="rx"><option value="">In attesa</option></select></label><label>Uscita MIDI<select id="tx"><option value="">In attesa</option></select></label></div>''')
s=s.replace('</style>','.ports{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,260px),1fr));gap:15px}.ports select{display:block;width:100%;margin-top:5px}.ports label{min-width:0}#portStatus{color:#ffd090;font-weight:600}#portAdvice{font-size:15px}#midi{background:#216659}#trace{background:#171e23;border-radius:6px;padding:12px}</style>')
s=s.replace('Usa prima Verifica USB in modalità update.', 'Firmware r5 invariato. Controlla le porte con lo strumento in S.uPd.').replace('INSTALLARE LAB 3 r5','INSTALLARE LAB 3 r5').replace('NTS1-mkI-USB-log.txt','NTS1-mkI-USB-r5b-log.txt')
s=s.replace('<div class="card"><h2>Generazione offline</h2>','<p><a href="#usb">Vai alle porte MIDI</a> · Puoi fare la verifica USB anche senza selezionare un file. Se carichi il VSB dopo la verifica, ripetila.</p><div class="card"><h2>Generazione offline</h2>').replace('<h2>Modalità update · USB</h2>','<h2 id="usb">Modalità update · USB</h2>')
t=src.with_name(src.name.replace('r5.html','r5b.html'));t.write_text(s)
for tag in ['data','core','wire']:
 part=lambda text:text.split('<script id="'+tag+'">')[1].split('</script>')[0]
 assert part(s)==part(src.read_text())
