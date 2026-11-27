# CineWind — verifiche e ottimizzazioni

## Installer Windows — 26 novembre 2026

L'installazione predefinita usa il profilo dell'utente e non richiede
l'elevazione obbligatoria. Rimane disponibile l'installazione per tutti gli
utenti; i percorsi predefiniti di app e VST3 seguono la modalità scelta.
Collegamento del menu e avvio finale usano la cartella dell'app come
directory di lavoro. Rimangono selezionabili entrambi i percorsi.

La verifica su Windows Server 2022 installa il vero pacchetto in un account
senza privilegi amministrativi: app e VST3 insieme, app sola, VST3 solo,
e pacchetto avviato da condivisione SMB autenticata. Una quinta installazione
controlla la modalità per tutti gli utenti. Passano quattro avvii e chiusure
della GUI, quattro caricamenti del VST3 e cinque disinstallazioni, con
confronto dei payload installati con quelli compilati. Il nome dell'uninstaller
viene letto dalla registrazione effettiva di Windows.

I controlli automatici girano soltanto in runner GitHub Actions temporanei;
non verificano l'ascolto su hardware audio fisico Windows.

## Installer Linux — 26 novembre 2026

Il pacchetto viene compilato su Ubuntu 22.04 con GCC 11 e verificato anche
in immagini pulite di Ubuntu 22.04 e 24.04, senza strumenti di sviluppo.
I binari richiedono al massimo GLIBC 2.35 e GLIBCXX 3.4.30, rispetto a
GLIBC 2.38 e GLIBCXX 3.4.32 del pacchetto precedente.

Le prove usano account normali, Xvfb e il vero archivio distribuito.
Controllano installazione completa, componenti separati, percorsi assoluti
e relativi con spazi e accenti, avvio diretto e dal collegamento del menu,
caricamento del VST3 e creazione della sua factory. I controlli includono
18 avvii della GUI e 9 caricamenti del VST3 nei tre ambienti.
Una destinazione già occupata viene rilevata prima di copiare i componenti.

Queste prove verificano installazione e caricamento; non costituiscono un
ascolto su dispositivi audio fisici Linux. Le modifiche riguardano installer
e verifiche: i sorgenti del DSP e della GUI rimangono invariati.

## Versione definitiva 1.0.0 — 25 novembre 2026

La versione definitiva include i 16 preset spaziali più Custom. La sfera di
12 capsule, i 36 generatori e le formule dei tre layer restano invariati.
In Custom, il confronto con il riferimento prima dei preset restituisce
**errore massimo assoluto 0 su 6.193.152 campioni**. I preset standard usano
il rendering direzionale 3D descritto nel README, con energia per capsula
normalizzata e transizioni fra matrici di 10 ms.

Verificati tutti i preset, ogni colonna della matrice delle 12 capsule,
la componente verticale, le assegnazioni manuali e il recupero delle sessioni
precedenti. Nel test di 136 blocchi audio, inclusi i cambi di matrice, non
avvengono allocazioni C++ e l'errore massimo del fade di riferimento è
9,31323e-9. Questi sono controlli del DSP, non misure acustiche dei diffusori.

Lo standalone mantiene l'avvio stereo e consente fino a 24 uscite attive.
Il test attraversa il vero `AudioProcessorPlayer` JUCE con un dispositivo
di prova senza ingressi e controlla negoziazione e rendering a 2/6/24/2 canali.
La stessa prova prima della correzione riproduceva il ripiego su due canali.
AU e VST3 mantengono il bus predefinito stereo senza ingressi.

La GUI aggiunge soltanto Output Preset tra Subwoofers e START/STOP.
Posizioni e aree cliccabili sono verificate a 0.6x, 1x e 2x.
Il test AU carica direttamente la nuova build, evitando copie precedenti
registrate nel sistema: controlla i 66 parametri e il rendering su tutte
le 16 uscite del bus 9.1.6.

## Archivio: verifica della pulizia del 24 novembre 2026

La verifica prima/dopo la pulizia confronta 6.193.152 campioni a 44,1/48/96 kHz
e blocchi di 32/128/512 campioni: **errore massimo assoluto 0**. Il codice del
processore audio differisce dal riferimento soltanto per l'intestazione autore.
Superati i controlli su START/STOP, stereo, transizioni del routing,
salvataggio/ripristino, sub, cambio frequenza e blocco audio vuoto.

La pulizia elimina codice di avvio inutilizzato e calcoli duplicati delle
scritte cliccabili. Le risorse PNG e Manrope coincidono con gli originali
incorporati nel programma. La Release usa Intel e Apple Silicon e firma
ad-hoc gratuita, mantenendo il percorso di build indicato sotto.

## Verifica del 16 novembre 2026

L'app standalone viene compilata esclusivamente in
`Builds/MacOSX/build/Debug/CineWind.app`.
La configurazione resta Debug, con ottimizzazione del compilatore `-O3`;
non è abilitato `fast-math`. Il valore è salvato sia nel progetto Xcode sia
nel file Projucer, per conservarlo durante la rigenerazione del progetto.

## Modifiche

- Matrice di uscita memorizzata e ricostruita solo quando cambiano conteggi o
  assegnazioni. Nessuna interpolazione dei coefficienti a routing stabile.
- Transizioni del routing di 10 ms, anche quando un'uscita viene disassegnata;
  eventuali ulteriori cambi ripartono dai coefficienti effettivamente udibili.
- Reset coerente dopo cambio dispositivo/frequenza e rispetto dello stato OFF
  dei layer all'avvio. Salvataggio/ripristino tramite `copyState`/`replaceState`.
- Scie con memoria circolare fissa di 48 punti, particelle preallocate e
  rimozione con compattazione stabile. Nessuna allocazione per ogni scia.
- Parametri GUI memorizzati, controllo del routing a 5 Hz e disegno delle scie
  escluso dai ridisegni che non intersecano il visualizzatore.
- Rimossi listener vuoto e gestione statica del LookAndFeel dei pulsanti.

Restano 12 generatori per ciascuno dei tre layer, le formule Perlin, il bus
interno a 12 capsule, i sub full range e i fade START/STOP e ON/OFF.
L'animazione resta a 25 fps con densità 140/300/1000 e spessori 16/8/4.
Icona, logo, colori, geometria e dimensionamento dei controlli non sono cambiati.

## Risultati

Il confronto comprende 6.193.152 campioni, a 44,1/48/96 kHz e blocchi
di 32/128/512 campioni, con variazioni dei parametri e START/STOP.

- Sorgenti precedenti e nuovi, entrambi compilati con `-O3`: **errore massimo 0**.
- Rispetto alla precedente build `-O0`: errore massimo assoluto `3,1963e-6`,
  riprodotto compilando anche i vecchi sorgenti con `-O3`. La differenza
  numerica proviene quindi dal compilatore, non dalle modifiche alle formule.
- A 48 kHz/128 campioni, mediana del callback: **696,72 µs → 53,71 µs**.
  I vecchi sorgenti già compilati con `-O3` impiegano 69,99 µs: la sola
  ottimizzazione del codice riduce ulteriormente il tempo di circa il 23%.
  Sono misure locali del callback, non una garanzia sulle latenze del sistema.
- Superati i controlli su avvio con layer OFF, START/STOP, disconnessione
  graduale, salvataggio/ripristino immediato, sub su uscita 24, cambio frequenza
  e blocco audio vuoto.
- Screenshot generati direttamente dai componenti delle due pagine a tre
  dimensioni: **sei immagini e tutti i rettangoli dei controlli identici**.
  Verificata anche la comparsa/scomparsa del vento tramite gli interruttori.

## Comandi ripetibili

```sh
./script/build_and_run.sh --verify
./script/check_engine.sh
./script/check_engine.sh spatial
./script/check_engine.sh standalone-outputs
./script/check_engine.sh spatial-gui
./script/check_engine.sh au
./script/check_engine.sh gui Builds/MacOSX/build/Debug/gui-checks
```

Il controllo audio supporta anche `record <file>` e `compare <file>` per
confrontare modifiche successive con un riferimento numerico. I prodotti di
test e i log restano nella cartella di build e sono esclusi da Git.
