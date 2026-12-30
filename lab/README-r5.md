# NTS-1 digital kit mkI · Preset LAB 3 · r5

Versione sperimentale per Korg M1.20 con pannello P1.00. Nessuna prova fisica della r5. Il pacchetto non include il VSB Korg. Per installare usa solo l'HTML r5 fornito separatamente. La pagina base-r4.html è un input storico per il generatore e i test di regressione.

## Prova sullo strumento

Usa il VSB originale della prima serie e il profilo USB da 1 KiB già usato per r4. Durante la scrittura non scollegare. Attendi DONE. Se compare F.ERR o manca DONE, conserva il log e interrompi le prove. Il ripristino Korg è stato simulato. La procedura non cancella intenzionalmente i preset già scritti.

A strumento riavviato in modalità normale, senza note o ARP attivi, richiama prima lo slot della r4 con doppio clic OSC, TYPE, poi OSC. Per una prova nuova usa un oscillatore di serie, doppio clic FILTER, TYPE e FILTER. Cambia il timbro e richiama lo stesso slot. Verifica anche dopo un riavvio normale. EG annulla la selezione. Se il pannello o l'audio si bloccano, annota separatamente quale dei due è rimasto attivo e l'ultimo codice.

## Correzioni

- Il parametro 40 di M1.20 restituisce il tempo interno. Il comando di scrittura accetta invece un valore di controllo che viene convertito. Il test esegue il codice della conversione Korg. Con il valore 1200 la r4 produce 3300 e fallisce la verifica. La r5 legge ancora il formato a 36 campi NPS1 e lascia il tempo corrente invariato durante LOAD. Verifica fino a 35 parametri, inclusi gli edit dell'oscillatore disponibili. Evita l'invio di valori già identici.
- Il timer nativo del display era a zero per menu ed esiti. Ora il menu usa la pagina temporanea, SAVE e LOAD durano 1000 ms, EXIT 500 ms. La conferma avviene al rilascio del pulsante. Il controllo dei lavori in attesa resta nel ciclo del pannello come nella r4.
- P-xx indica l'ID del parametro non confermato. Alcuni parametri potrebbero essere già cambiati prima dell'errore. EMPT indica uno slot vuoto. L-IO o S-IO indicano un errore di accesso, L-CK o S-CK dati o valori non validi. WAIT riguarda la coerenza dello stato o delle unità. NOTE, UNIT, RDY1, RDY2, MODE, STAK e IRQ segnalano condizioni che impediscono l'operazione.
- Gli indirizzi di memoria rimangono quelli della r4. I due settori esterni da 4 KiB a 0x30000 e 0x31000 restano sperimentali. Nessuna formattazione automatica dei banchi. Il bootloader e l'immagine del pannello sono invariati. Il numero di versione riportato resta 1.20.

## Riproduzione

Colloca il VSB Korg 1.20 originale in ../main-120.vsb rispetto alla cartella dei sorgenti. Usa Python 3 con ziglang 0.13.0, pyelftools e unicorn, oltre a GCC, Bash e Node.js. Esegui bash verifica.sh nella cartella. I test sono locali e non inviano dati allo strumento. I test emulano il codice ARM con periferiche, RTOS e funzioni DSP simulate. Non misurano il comportamento elettrico, la latenza fisica, la resa del suono né l'uso reale dello stack. I test USB usano il parser del bootloader in emulazione e un trasporto Web MIDI simulato.

VSB Korg originale SHA-256 2b2aa6cc84d74edce38f017f74714a260ec0dd1f9b33b521fb4440a5ca5b4302

VSB generato r5 SHA-256 eaf6c473301c58f80a791b62ceb02ed551fada68d517b5264d611aad8fde723c
