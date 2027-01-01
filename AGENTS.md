# Istruzioni di progetto

## Testi e grafica condivisi tra plugin e app

- Prima di creare o modificare un'interfaccia, individuare i sorgenti e gli asset di riferimento approvati.
- Riutilizzare le stringhe esatte, conservando maiuscole, minuscole, spazi, punteggiatura, emoticon e caratteri Unicode. Non riscriverle o tradurle senza richiesta esplicita.
- Per il cappuccino usare `Buy me a cappuccino! :)` come etichetta breve. Se è prevista la frase desktop completa, conservare `click here and buy me a cappuccino! :)`.
- Riutilizzare gli asset approvati, inclusi sorriso e fumo della tazza. Verificarne la visibilità alle dimensioni di destinazione.
- Prima della release confrontare le stringhe condivise con il riferimento, preferibilmente con un test automatico, e verificare la resa grafica. Mantenere invariato ciò che non è stato richiesto di modificare.
- Nei nuovi plugin e nelle nuove app includere queste regole in `AGENTS.md` fin dalla creazione.
