# NTS-1 Firmware Lab · mkI

**LAB r7.5 · preset interni, HOLD sull’inviluppo, backup via USB · editor unico (Editor MIDI, Librarian, Installer USB)**

Progetto indipendente per Korg NTS-1 digital kit di prima serie, con sistema M1.20 e pannello P1.00. Per il **mkII** usa il progetto separato [MTXT-1](https://github.com/mongio/nts1-mkii-firmware-lab).

## Editor

[NTS1-MkI-LAB-Editor-r7.html](web/NTS1-MkI-LAB-Editor-r7.html) · scaricalo con **Download raw file** e aprilo in Chrome o Edge sul computer. Consenti MIDI con SysEx.

| Scheda | Avvio del synth | Funzioni |
| --- | --- | --- |
| Editor MIDI | Normale | Tipi e manopole di OSC, FILTER, EG, MOD, DELAY, REVERB e ARP via CC |
| Librarian | Normale | Unità logue come nel Librarian Korg: trascini i file sugli slot liberi (anche .prlgunit e .mnlgxdunit), sposti le unità tra gli slot, segni quelle da togliere e installi tutto con un pulsante. Esportazione affidabile con r7. Preset P01–P32: lettura, backup, ripristino verificato, svuotamento |
| Installer USB | Tieni premuto OSC mentre colleghi il cavo USB, controlla S.uPd | Verifica le porte, genera e installa la r7 oppure ripristina il sistema Korg originale |

Per generare il firmware serve il VSB originale estratto dal [pacchetto Korg 1.20](https://www.korg.com/us/support/download/software/0/832/4458/). Il file resta sul computer. Il repository contiene il codice della modifica e non distribuisce immagini VSB.

**Rischio di mancato avvio o perdita di dati.** Salva prima le unità che vuoi conservare. Collega un solo mkI e chiudi le altre applicazioni MIDI. Durante la scrittura non scollegare lo strumento. Attendi DONE sul display prima di riavviare.

## Preset sullo strumento

Dopo un avvio normale, rilascia le note e ferma l’arpeggiatore.

- **Salva** con doppio clic su FILTER. Scegli SP01–SP32 con TYPE. Premi e rilascia FILTER per sovrascrivere lo slot.
- **Carica** con doppio clic su OSC. Scegli LP01–LP32 con TYPE. Premi e rilascia OSC per richiamare il timbro. Il tempo corrente resta invariato.
- **Annulla** con EG prima della conferma.
- **HOLD** · doppio clic su EG, oppure EG tenuto e TYPE indietro di un passo (come su MTXT-1): le note restano suonate (con l’arpeggiatore fa da latch), una nota nuova prende il posto della precedente. Lo stesso gesto per uscire (HOFF). La pressione lunga di EG resta il tremolo Korg. Per SAVE e LOAD esci prima da HOLD.

## Novità della r7

- HOLD sull’inviluppo con doppio clic su EG (la pressione lunga è già usata da Korg per il tremolo).
- Lettura delle unità logue installate attraverso il canale MK1, a blocchi da 112 byte: il dump Korg 4Ah perde byte via USB e rendeva inaffidabili esportazione e backup.
- Librarian in stile Korg: modifiche in sospeso (nuove unità, spostamenti con il comando Korg 1Eh, rimozioni) applicate e verificate con un solo pulsante.

## Novità della r6

- Dopo LOAD il firmware ridisegna la pagina aperta (OSC, FILTER, EG, MOD, DELAY, REVERB, ARP) con la routine Korg del pannello: il display mostra il suono richiamato.
- Un salvataggio interrotto, anche il primo, non blocca più la memoria preset. I dati estranei nella zona preset vengono ancora rispettati: S-CK o L-CK e nessuna scrittura.
- Un edit dell’oscillatore utente che il synth non ha riportato al salvataggio non rende più il preset impossibile da caricare.
- Canale SysEx MK1 v1 per il Librarian: lettura, scrittura e cancellazione dei 32 slot. Le scritture aspettano che il synth sia fermo (niente note, arpeggio o menu aperto). I SysEx Korg restano intatti.
- I preset di r4 e r5 restano validi.

## Stato delle prove

| Versione | Risultato |
| --- | --- |
| r5 su hardware | SAVE e LOAD funzionano. Dopo LOAD il display poteva restare sull’oscillatore precedente |
| r6 su hardware | Display dopo LOAD, preset, backup dei preset e caricamento delle unità confermati. Il dump Korg delle unità arriva tronco |
| r7 in emulazione | Come la r6, più HOLD, lettura delle unità via MK1 e Librarian a modifiche in sospeso |
| r6 in emulazione | Tutte le prove di `lab/verifica.sh` passate: memoria preset con interruzioni simulate, codice ARM della patch sul firmware Korg emulato, installazione e ritorno al Korg nel bootloader emulato, editor contro un NTS-1 simulato |
| r7 su hardware | Provata il 30/12/2026: preset, display dopo LOAD, Librarian, esportazione e backup delle unità, HOLD |
| r7.5 su hardware | Installata e provata il 30/12/2026 (SHA-256 `5094cf6f2f13…`): il synth risponde «firmware LAB r7.5», tutte le funzioni confermate |

[Protocollo SysEx MK1](lab/sysex.h) · [Sorgenti e test](lab/) · [Sequenza di verifica](lab/verifica.sh)

## Compilazione e test locali

Usa Bash, GCC con ASan e UBSan, Python 3 con il comando python disponibile e Node.js 20 o successivo. Copia il VSB originale nella radice del progetto con il nome main-120.vsb. In un ambiente Python dedicato esegui

```sh
python3 -m pip install ziglang==0.13.0 pyelftools==0.33 unicorn==2.1.4
cd lab
npm install
bash verifica.sh
```

I test non inviano dati al synth. VSB Korg originale SHA-256 2b2aa6cc84d74edce38f017f74714a260ec0dd1f9b33b521fb4440a5ca5b4302.
