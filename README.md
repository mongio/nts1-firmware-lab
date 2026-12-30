# NTS-1 Firmware Lab · mkI

**Preset LAB 3 · firmware sperimentale r5 · installer USB r5b**

Progetto indipendente per Korg NTS-1 digital kit di prima serie, con sistema M1.20 e pannello P1.00. Per il **mkII** usa il progetto separato [MTXT-1](https://github.com/mongio/nts1-mkii-firmware-lab).

## Strumenti

Scarica il file HTML con il pulsante **Download raw file** di GitHub e aprilo in Chrome o Edge sul computer. Consenti MIDI e SysEx.

| Strumento | Avvio del synth | Funzioni |
| --- | --- | --- |
| [Installer r5b](web/NTS1-MkI-Presets-LAB3-Installer-r5b.html) | Tieni premuto OSC mentre colleghi il cavo USB. Controlla che appaia S.uPd | Elenca le porte, verifica il bootloader, genera e installa la r5 oppure ripristina il sistema originale |
| [Librarian LAB](web/NTS1-MkI-Librarian-LAB.html) | Normale | Legge gli slot e permette di esportare le unità Logue. Non gestisce i preset interni |

La verifica USB è di sola lettura. Per generare il firmware occorre il VSB originale estratto dal [pacchetto Korg 1.20](https://www.korg.com/us/support/download/software/0/832/4458/). Il file resta sul computer. Il repository contiene il codice della modifica e non distribuisce immagini VSB.

**Rischio di mancato avvio o perdita di dati.** La r5 e il ripristino sono stati provati in emulazione. Salva prima le unità che vuoi conservare. Collega un solo mkI e chiudi le altre applicazioni MIDI. Seleziona esclusivamente le sue porte. Se il modello o la coppia di porte sono incerti, fermati alla verifica USB ed esporta il log. Durante la scrittura non scollegare lo strumento. Attendi DONE sul display prima di riavviare.

## Preset

Dopo un avvio normale, rilascia le note e ferma l’arpeggiatore.

- **Salva** con doppio clic su FILTER. Scegli SP01–SP32 con TYPE. Premi e rilascia FILTER per sovrascrivere lo slot.
- **Carica** con doppio clic su OSC. Scegli LP01–LP32 con TYPE. Premi e rilascia OSC per richiamare il timbro. Il tempo corrente resta invariato.
- **Annulla** con EG prima della conferma.

## Stato delle prove

| Versione | Risultato |
| --- | --- |
| r4 su hardware | Installazione e menu raggiunti. Segnalati blocco su SAVE ed ERR durante LOAD |
| r5 in emulazione | Riprodotto l’errore sul tempo della r4. Verificati il richiamo del preset precedente e la durata di un secondo delle conferme. Resta da controllare la risposta del pannello reale |
| r5b con MIDI simulato | Stesso firmware r5. Elenco di tutte le porte, selezione manuale, log e controllo della coppia prima della scrittura. Rilevamento sul dispositivo reale da confermare |

[Note tecniche e codici display](lab/README-r5.md) · [Sorgenti e test](lab/) · [Sequenza di verifica](lab/verifica.sh)

## Compilazione e test locali

Usa Bash, GCC con ASan e UBSan, Python 3 con il comando python disponibile e Node.js 20 o successivo. Copia il VSB originale nella radice del progetto con il nome main-120.vsb. In un ambiente Python dedicato esegui

```sh
python3 -m pip install ziglang==0.13.0 pyelftools==0.33 unicorn==2.1.4
cd lab
bash verifica.sh
```

I test non inviano dati al synth. Ricompilano la patch, confrontano l’installer generato con quello in web e simulano il trasferimento e il ritorno al sistema originale. Il file base-r4.html serve solo per la regressione. Per le prove usa l’installer r5b in web.
