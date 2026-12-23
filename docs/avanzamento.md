# Avanzamento punto per punto

## 1. Analisi dell'iMac e delle fonti

- [x] Modello, risoluzione, scala e riserva della barra rilevati.
- [x] Percorso palette Omarchy e aggiornamento del tema verificati.
- [x] Origine e struttura dei dati Codex individuate nel plugin `omarchy.agents`.
- [x] Installazione Navidrome e disponibilità dello storico verificate in sola lettura.
- [x] Fonti candidate per meteo, voli, mercati, orologi e video confrontate.
- [ ] Player dei quattro canali verificati dentro il riquadro Qt WebEngine, senza scegliere al posto dell'utente le preferenze cookie.
- [ ] Webcam: manca il repository di riferimento che Marius indicherà.

## 2. Progettazione

- [x] Layout iniziale calcolato sul viewport effettivo 2560 × 1392.
- [x] Anteprima visiva preparata con dati demo chiaramente marcati e approvata come disposizione iniziale.
- [x] Resa verificata nel tema Omarchy corrente e con `flexoki-light`.
- [x] Dimensione dei testi collegata a `font.base-size` di Omarchy e riletta live.
- [x] Disposizione iniziale approvata da Marius; la verifica di leggibilità alla normale distanza da scrivania resta aperta.
- [ ] Stati errore/stale da verificare insieme alle fonti reali.

## 3. Mappa

- [x] Mappa vettoriale OpenStreetMap/OpenFreeMap interattiva, centrata su Brașov e Codlea.
- [x] Trascinamento, zoom, attribuzione del provider e limite di quattro tile request parallele.
- [x] Griglia meteo di 49 punti con copertura nuvole e precipitazioni, animata su 6 ore passate, frame corrente di modello e 8 ore di previsione, con etichetta temporale e aggiornamento.
- [x] Traffico ADS-B aggiornato ogni 3 minuti; selezione aereo e dettagli solo per campi presenti nel feed.
- [x] Punti webcam configurabili, con cambio temporaneo del video; manca ancora il repository GitHub che Marius indicherà e una fonte video reale.

## 4–9. Altri componenti

- [x] RSS configurabile, lista verticale, titoli/fonti/orari e apertura articolo; BBC World e Al Jazeera sono feed di prova modificabili nella configurazione locale.
- [ ] Player TV unico predisposto sulle pagine ufficiali Digi24, Rai News 24, BBC News ed Euronews; avvio silenzioso e audio controllabile. Verifica del playback dalla Romania e sostituzione webcam reale ancora da verificare.
- [x] Lista webcam locale con watcher, punti selezionabili sulla mappa e sostituzione temporanea del video TV; HLS e pagine HTTPS gestiti, URL reali ancora da configurare.
- [x] Lettura live del record locale del plugin Codex con limiti, reset e contatori disponibili; i dati assenti restano indicati come non disponibili.
- [x] Now playing via API Subsonic e cronologia in sola lettura per oggi, ultimi 7 e 30 giorni, con distinti e attività 24h.
- [x] UI Navidrome distingue le riproduzioni segnalate dal client da una connessione attiva; il protocollo non garantisce sessioni idle o stato play/pause.
- [ ] Verifica live di `getNowPlaying` in attesa di credenziali Navidrome valide; nel file locale la password è vuota.
- [x] Dieci orologi con fusi IANA e ora/data locali.
- [x] Meteo, copertura nuvolosa, alba e tramonto per le dieci città tramite una richiesta Open-Meteo ogni 15 minuti.
- [x] Prezzi EUR, variazioni 24h e sparkline crypto Binance.
- [x] Prezzi/variazioni/sparkline AAPL, MSFT e TSLA via Twelve Data; chiave del piano gratuito configurata fuori dal repository e quote, candele e cambio USD/EUR verificati.
- [x] Stato apertura Nasdaq, quando il provider restituisce il campo `is_market_open`.

## 10–11. Consegna e verifica

- [x] Avvio manuale dal launcher, senza autostart.
- [x] Configurazione di esempio e campo API Twelve Data; credenziali restano nella configurazione locale fuori dal repository.
- [x] Build, test Qt e `qmllint`.
- [x] Resa visiva su display reale con la procedura Omarchy.
- [ ] Verifica del playback TV, dei limiti live per fonte e uso prolungato sulla GPU dell'iMac.
- [x] Guida avvio, configurazione, RSS, Navidrome, azioni e webcam nel README e nei JSON di esempio.
