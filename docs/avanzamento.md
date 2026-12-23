# Avanzamento punto per punto

## 1. Analisi dell'iMac e delle fonti

- [x] Modello, risoluzione, scala e riserva della barra rilevati.
- [x] Percorso palette Omarchy e aggiornamento del tema verificati.
- [x] Origine e struttura dei dati Codex individuate nel plugin `omarchy.agents`.
- [x] Installazione Navidrome e disponibilità dello storico verificate in sola lettura.
- [x] Fonti candidate per meteo, voli, mercati, orologi e video confrontate.
- [x] Preferenza cookie richiesta: accetta solo i necessari quando la pagina riconosce il comando; gli altri banner restano interattivi.
- [ ] Riproduzione effettiva dei quattro canali nel riquadro Qt WebEngine da confermare nell'uso reale.
- [ ] Webcam: manca il repository di riferimento che Marius indicherà.

## 2. Progettazione

- [x] Layout iniziale calcolato sul viewport effettivo 2560 × 1392.
- [x] Anteprima visiva preparata con dati demo chiaramente marcati e approvata come disposizione iniziale.
- [x] Resa verificata nel tema Omarchy corrente e con `flexoki-light`.
- [x] Dimensione dei testi collegata a `font.base-size` di Omarchy e riletta live.
- [x] Disposizione iniziale approvata da Marius; la verifica di leggibilità alla normale distanza da scrivania resta aperta.
- [x] Stati errore e dati non aggiornati distinti per fonte; i pannelli conservano l'ultimo dato valido con il suo orario quando un aggiornamento fallisce.

## 3. Mappa

- [x] Mappa vettoriale OpenStreetMap/OpenFreeMap interattiva, centrata su Brașov e Codlea.
- [x] Trascinamento, zoom, attribuzione del provider e limite di quattro tile request parallele.
- [x] Temperature in °C per Brașov, Codlea, Săcele, Sf. Gheorghe e Făgăraș; i nomi restano visibili quando manca un dato.
- [x] Griglia meteo di 49 punti con copertura nuvole e precipitazioni, animata su 6 ore passate, modello attuale e 8 ore di previsione, con stato, data di aggiornamento e indicazione esplicita dei dati scaduti.
- [x] Traffico ADS-B aggiornato ogni 3 minuti; simboli distinguono velivoli civili, militari e senza classificazione; selezione aereo e dettagli solo per campi presenti nel feed.
- [x] Punti webcam configurabili e selezionabili anche tramite etichetta, con cambio temporaneo del video; manca ancora il repository GitHub che Marius indicherà e una fonte video reale.
- [x] Overlay, marcatori e stato della mappa seguono la palette Omarchy anche dopo un cambio tema.

## 4–9. Altri componenti

- [x] RSS configurabile con aggiornamento ogni 15 minuti, feed Atom/RSS, data ordinata, immagini con placeholder, massimo 40 articoli e apertura dei link HTTPS; errori parziali mantengono gli ultimi articoli validi e il loro orario reale.
- [x] Player TV unico configurato con Digi24, RaiPlay ufficiali e live YouTube ufficiali BBC News ed Euronews; audio silenzioso, preferenza cookie solo necessari guidata da eventi DOM, comando volume, apertura nel browser e riprova per pagine e flussi HLS.
- [ ] Accessibilità effettiva dei singoli player dalla Romania e sostituzione con una webcam reale: dipendono da geoblocchi, policy del provider e fonti webcam che Marius fornirà.
- [x] Lista webcam locale con watcher, punti selezionabili sulla mappa e sostituzione temporanea del video TV; HLS e pagine HTTPS gestiti, URL reali ancora da configurare.
- [x] Lettura live del record locale del plugin Codex con limiti, reset, ora effettiva di aggiornamento e contatori di prompt, token e sessioni; campi assenti non diventano zero.
- [x] Now playing via API Subsonic e cronologia SQLite in sola lettura per oggi, ultimi 7 e 30 giorni, con brani distinti, attività 24h disponibile solo quando la query riesce, timestamp separati e dati precedenti marcati come non aggiornati in caso di errore.
- [x] UI Navidrome distingue le riproduzioni segnalate dal client da una connessione attiva; il protocollo non garantisce sessioni idle o stato play/pause.
- [x] Verifica live di `getNowPlaying` completata con l'account Navidrome locale; il server risponde correttamente e al controllo non risultavano riproduzioni in corso. Le credenziali restano in `sources.json` con permessi `0600`.
- [x] Dieci orologi con fusi IANA e ora/data locali.
- [x] Dieci orologi nell'ordine richiesto, sempre da sinistra a destra, con date locali, temperature, copertura nuvolosa, alba/tramonto e fusi IANA gestiti da Qt.
- [x] Prezzi EUR, variazioni 24h e sparkline crypto Binance; ogni riga conserva l'ora effettiva del dato e marca prezzo/grafico non aggiornati.
- [x] Prezzi/variazioni/sparkline AAPL, MSFT e TSLA via piano gratuito Twelve Data; conversione USD/EUR, orario del cambio e stato separato per quote, cambio e grafico. In caso di errore resta visibile il dato precedente con indicazione gialla e dettaglio nel tooltip.
- [x] Stato apertura Nasdaq, quando il provider restituisce il campo `is_market_open`.

## 10–11. Consegna e verifica

- [x] Avvio manuale dal launcher, senza autostart.
- [x] Configurazione di esempio e campo API Twelve Data; credenziali restano nella configurazione locale fuori dal repository.
- [x] Build, test Qt e `qmllint`.
- [x] Resa visiva su display reale con la procedura Omarchy.
- [ ] Riproduzione TV reale, disponibilità dei limiti live per fonte e uso prolungato sulla GPU dell'iMac dipendono da player e rete; la preferenza cookie e i controlli di recupero sono implementati.
- [x] Guida avvio, configurazione, RSS, Navidrome, azioni e webcam nel README e nei JSON di esempio.
