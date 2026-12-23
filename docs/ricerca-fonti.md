# Ricerca locale e fonti candidate

Verifiche raccolte il 23 dicembre 2026. Le fonti esterne possono cambiare condizioni, limiti e disponibilità; l'app dovrà mostrare fonte e aggiornamento effettivo.

## Hardware e Omarchy

- Sistema rilevato: iMac13,2, Intel Core i7-3770, GPU NVIDIA GeForce GTX 675MX, 7.7 GiB RAM rilevata.
- Monitor: 2560 × 1440, scala 1. Hyprland riporta `reserved top = 48`, quindi l'area disponibile per la finestra massimizzata è 2560 × 1392.
- Omarchy 4.6.2. La palette è `~/.local/state/omarchy/current/theme/colors.toml`. Omarchy sostituisce la cartella del tema e aggiorna `~/.local/state/omarchy/current/theme.generation`; il componente Theme segue anche il cambio file/cartella e riaggancia i watcher.
- La dimensione testo impostata sul sistema è 11 px (`~/.config/omarchy/shell.toml`, `font.base-size`). Il componente Theme osserva anche questa preferenza per scalare le etichette live.
- Il desktop usa `en`, mentre Marius ha chiesto l'interfaccia italiana. La lingua dell'app sarà salvata nella configurazione dell'app, senza cambiare la lingua globale di Omarchy.
- L'app rimane manuale: il launcher potrà aprirla, ma non ci sarà una voce di autostart.

## Codex

- Il plugin presente è `omarchy.agents`. La sua UI legge i record locali che `omarchy-agent-usage-update` scrive sotto `~/.local/state/omarchy/agents/usage/`.
- Per Codex esiste `codex.json`, leggibile dall'utente locale (permessi 0600). Lo schema osservato contiene `limits[]` con percentuale e reset, `limitsStale`, `limitsFetchedAt`, `updatedAt`, prompt/sessioni, token giornalieri e utilizzo per modello.
- Integrazione prevista: leggere il record locale e osservare le modifiche con QFileSystemWatcher. Nessuna chiave API aggiuntiva.
- Il record può diventare obsoleto o non pronto; queste condizioni vanno rese visibili, senza conservare nel repository nomi account o contatori personali.

## Navidrome

- Navidrome risponde su `http://127.0.0.1:4533`; il Compose locale indica Navidrome 0.64.2.
- La configurazione e il database sono nel progetto fratello `LibreriaMusica`; il database è stato aperto solo in modalità SQLite read-only.
- Lo schema attivo contiene `scrobbles` con media file, utente e timestamp di invio, oltre alle annotazioni per play count e ultima riproduzione. Sono presenti eventi recenti, perciò i conteggi oggi/7/30 giorni sono calcolabili senza creare un archivio parallelo.
- La documentazione Navidrome dichiara che lo storico nativo registra i brani da quando il server usa una versione compatibile; i brani già esistenti prima dell'attivazione dello storico potrebbero non avere una cronologia completa.
- La cronologia legge `scrobbles` con connessione SQLite read-only e `PRAGMA query_only=ON`; aggrega ascolti, brani distinti e attività oraria per oggi e per finestre mobili di 7/30 giorni. Non conserva un secondo storico e non legge dati identificativi dell'account.
- Per la riproduzione l'app chiama `getNowPlaying` tramite API Subsonic. Con Navidrome 0.64.2 servono username e password nella configurazione privata `sources.json`; nelle versioni che supportano API key è disponibile il campo dedicato. Le credenziali non vanno inserite nel repository o in chat.
- `getNowPlaying` mostra le riproduzioni segnalate dai client; non è un elenco affidabile di connessioni idle e il payload standard non garantisce uno stato play/pause. L'interfaccia espone perciò la dicitura “riproduzioni segnalate” e il nome player/minuti fa soltanto quando il server li restituisce.

## Meteo, mappa e voli

- **Meteo:** Open-Meteo offre condizioni correnti, temperatura, nuvolosità, precipitazioni, dati orari e alba/tramonto; l'API non richiede chiave e l'accesso gratuito è per uso non commerciale. L'app legge temperatura, nuvolosità, precipitazioni, alba e tramonto delle dieci città e carica una griglia di 49 punti attorno a Brașov ogni 15 minuti. La griglia mostra dati orari passati/modellati e previsioni future animate; non è un'immagine satellitare né un radar osservato.
- **Precipitazioni:** integrate come valori di modello per i punti/griglia, non come radar osservato. Le mappe OWM 3.0 con radar e animazione sono a pagamento (prezzi pubblicati da 250 USD/mese), quindi non sono una dipendenza adatta a questa app personale.
- **Base map scelta:** MapLibre GL JS 6.23.1 con lo stile Liberty di OpenFreeMap e dati OSM/OpenMapTiles. OpenFreeMap dichiara il servizio pubblico senza chiave e impone al massimo quattro richieste parallele per client; il codice le limita a quattro. L'attribuzione generata dallo stile resta visibile. OpenStreetMap Standard resta una fonte raster alternativa, ma i tile sono pensati per uso interattivo modesto e hanno mostrato tempi iniziali inadatti alla griglia 2560×1392.
- **Voli:** una richiesta ADSB.lol centrata su Brașov (raggio 120 NM) ha restituito HTTP 200 e 43 velivoli disponibili. Campi osservati includono callsign, posizione, quota barometrica/geometrica, velocità al suolo, track, squawk, categoria e tipo quando presenti. Le rotte origine/destinazione non sono garantite nel record posizione. Non dedurre compagnia, rotta o classificazione militare se la fonte non le fornisce esplicitamente.
- ADSB.lol al momento non richiede chiave per il feed pubblico, ma documenta limiti dinamici e la possibilità futura di richiedere chiave/feeder. L'app interroga l'area ogni 3 minuti e rende visibili dati non disponibili; classificazione militare è mostrata solo se il feed la fornisce esplicitamente.

## News e TV

- RSS di prova scelti per la preview: BBC World e Al Jazeera; l'elenco finale resta configurabile e verrà deciso più avanti. Le immagini saranno lette da `media:thumbnail`, enclosure o immagine nel feed; altrimenti il riquadro usa un placeholder.
- **Digi24:** pagina LIVE ufficiale presente e raggiungibile dal browser locale in Romania. La pagina mostrava un player senza durata e un consenso cookie ancora aperto: il video non è stato avviato perché scegliere per l'utente il trattamento cookie sarebbe una decisione esplicita. Il player incorporato va quindi verificato dopo l'interazione dell'utente.
- **Rai News 24:** RaiPlay pubblica la pagina ufficiale della diretta; la disponibilità geografica dalla Romania e il playback integrato non sono ancora confermati.
- **BBC News:** la BBC documenta la diretta BBC.com per Stati Uniti e Australia; iPlayer è limitato al Regno Unito. Esiste una diretta sul canale YouTube ufficiale, ma va verificata in Romania e Qt WebEngine prima di dichiararla funzionante.
- **Euronews:** il sito ufficiale espone un player live incorporato via Dailymotion. La pagina è raggiungibile, ma mostra un dialogo cookie; la riproduzione in-app resta da provare dopo la scelta dell'utente.
- Implementazione: il riquadro unico ora carica le pagine ufficiali, silenzia audio all'avvio, abilita il controllo volume e rende evidenti le azioni cookie/play. Le webcam configurabili passano allo stesso riquadro; HLS usa hls.js 1.7.5 con licenza Apache 2.0. Nessun flusso protetto viene estratto. La riproduzione e i vincoli geografici vanno ancora verificati con un'interazione reale.

## Orologi

- I dieci fusi sono identificati da zone IANA e saranno convertiti con Qt `QTimeZone`: America/Los_Angeles, America/New_York, Europe/London, Europe/Paris, Europe/Rome, Europe/Berlin, Europe/Budapest, Europe/Bucharest, Europe/Moscow, Asia/Shanghai.
- Open-Meteo può fornire meteo e alba/tramonto per tutte le coordinate; la risposta indica offset e fuso locale. La conversione dell'ora sarà gestita da Qt, non da offset hard-coded, per i cambi legali dell'ora.

## Mercati

- **Crypto:** l'endpoint pubblico Binance `data-api.binance.vision` fornisce ticker 24h e candele orarie per BTC/EUR, ETH/EUR, LTC/EUR e SOL/EUR. L'app aggiorna dati e sparkline ogni 15 minuti senza chiave.
- **Azioni:** Twelve Data Basic offre dati real-time USA per uso personale/interno, richiede una chiave e pubblica limiti di 8 crediti/minuto e 800 al giorno. Il codice legge quote/candele per AAPL, MSFT e TSLA e converte i prezzi con USD/EUR. La chiave va inserita privatamente in `markets.twelveDataApiKey` nel file `~/.config/omarchy-control-room/sources.json`; senza chiave i valori restano vuoti. Le quote vengono richieste a intervalli di 15 minuti, insieme alle candele, entro il limite pubblicato se il piano resta invariato.
- **Seduta:** AAPL, MSFT e TSLA sono titoli Nasdaq. Il calendario Nasdaq pubblica orari e chiusure/chiusure anticipate; la UI indicherà stato e sessione con timezone America/New_York.

## Credenziali e dati mancanti

- Da raccogliere privatamente nella configurazione locale: chiave Twelve Data e username/password Navidrome (oppure API key quando supportata dal server).
- Da Marius: URL del repository GitHub con la lista webcam.
- Da scegliere successivamente: RSS definitivi.
- Le credenziali saranno fuori da Git e archiviate in una cartella di configurazione utente protetta. Gli errori delle singole fonti non bloccheranno gli altri pannelli.

## Riferimenti

- [Open-Meteo docs](https://open-meteo.com/en/docs) e [prezzi/limiti](https://open-meteo.com/en/pricing)
- [ADSB.lol API](https://github.com/adsblol/api)
- [OpenStreetMap tile policy](https://operations.osmfoundation.org/policies/tiles/)
- [OpenFreeMap](https://openfreemap.org/), [termini del servizio](https://openfreemap.org/tos/) e [release MapLibre GL JS](https://github.com/maplibre/maplibre-gl-js/releases/tag/v6.23.1)
- [Navidrome Subsonic/OpenSubsonic API](https://navidrome.org/docs/developers/subsonic-api/) e [scrobbling/history](https://www.navidrome.org/docs/usage/scrobbling/)
- [Twelve Data pricing](https://twelvedata.com/pricing) e [documentazione API](https://twelvedata.com/docs/introduction/libraries)
- [Binance Spot REST docs](https://developers.binance.com/en/docs/products/spot/rest-api) e [ticker/candles](https://developers.binance.com/en/docs/products/spot/rest-api/market-data-endpoints)
- [Nasdaq calendar](https://www.nasdaq.com/market-activity/stock-market-holiday-schedule)
- [Digi24 LIVE](https://www.digi24.ro/live/digi24), [Rai News 24](https://www.raiplay.it/dirette/rainews24), [BBC News live help](https://help.bbc.com/hc/en-us/articles/42343579768851-Can-I-watch-the-BBC-News-channel-online-via-BBC-com-and-or-BBC-app), [Euronews Live](https://www.euronews.com/live)
- [hls.js releases](https://github.com/video-dev/hls.js/releases) (versione fissata 1.7.5)
