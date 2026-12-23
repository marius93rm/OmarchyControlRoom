# Omarchy Control Room

Control room personale in stile NASA per l'iMac con Omarchy. L'app usa Qt Quick/C++ e occupa l'area massimizzata del monitor, lasciando libera la barra Omarchy superiore.

La prima anteprima è dimensionata sullo schermo rilevato: 2560 × 1440 px, scala 1, con 48 px riservati alla barra. Il layout mantiene sempre visibili mappa, RSS, video, consumi Codex, Navidrome, mercati e dieci orologi.

## Anteprima layout

![Anteprima della schermata in tema Omarchy attivo](docs/anteprima-layout.png)

La mappa centrale è interattiva e usa OpenFreeMap con dati OpenStreetMap, tramite MapLibre GL JS. I marcatori, le notizie, i valori Codex, i mercati e il meteo visibili nella preview sono dati dimostrativi, contrassegnati nell'interfaccia. È stata controllata anche la resa dell'interfaccia con tema chiaro in [`docs/anteprima-layout-tema-chiaro.png`](docs/anteprima-layout-tema-chiaro.png).

La mappa richiede una connessione internet. Il progetto limita le richieste vettoriali parallele a quattro e mostra l’attribuzione fornita dallo stile.

L'app resta in italiano come richiesto. Colori, modalità chiara/scura e arrotondamento seguono Omarchy; anche il corpo dei testi segue `base-size` in `~/.config/omarchy/shell.toml` senza cambiare la configurazione globale.

## Sviluppo

```bash
bin/build
bin/test
bin/run
```

Per installare il launcher nel menu applicazioni di Omarchy, eseguire `cmake --install build --prefix ~/.local`; l'app non viene aggiunta all'avvio automatico. `bin/run` avvia la build locale.

## Controlli

| Tasto | Azione |
| --- | --- |
| `?` | Mostra o nasconde le scorciatoie |
| `Space` o `M` | Attiva o disattiva l'audio |
| `Q` | Chiude la control room |

La prima volta si può copiare la configurazione di esempio nella cartella utente:

```bash
install -d -m 700 ~/.config/omarchy-control-room
cp config/sources.example.json ~/.config/omarchy-control-room/sources.json
chmod 600 ~/.config/omarchy-control-room/sources.json
```

La lista RSS è configurabile in `newsRss`. La chiave Twelve Data è stata configurata in locale su questo iMac e verificata; per un'altra installazione si inserisce in `markets.twelveDataApiKey`. Il programma la legge solo dalla configurazione locale. I prezzi crypto EUR usano l'endpoint pubblico Binance. Per Navidrome la cronologia viene letta in sola lettura dal database locale; la riproduzione corrente usa l'API Subsonic. Il server installato è Navidrome 0.64.2, quindi configurare `navidrome.username` e `navidrome.password`; nelle versioni che supportano API key si può usare `navidrome.apiKey`. `baseUrl` deve puntare a loopback HTTP o a un host HTTPS. Proteggere `sources.json` con permessi `0600`. Il progetto non contiene credenziali.

Le fonti RSS definitive e la lista webcam restano configurabili. La forma della configurazione webcam è in [`config/webcams.example.json`](config/webcams.example.json); Marius fornirà il repository di riferimento in seguito.

Per abilitare la lista webcam di esempio, copiare il file in `~/.config/omarchy-control-room/webcams.json`, abilitarne le voci e sostituire URL e coordinate con fonti HTTPS reali. I tipi `page` e `hls` sono supportati; alcuni provider possono comunque impedire la riproduzione incorporata.

Il player TV parte da Digi24 LIVE; Rai News 24 usa la diretta RaiPlay e BBC News ed Euronews usano le rispettive pagine Live ufficiali YouTube. Qt WebEngine mantiene il proprio profilo cookie persistente e avvia l'audio silenziato. La preferenza locale rifiuta i cookie opzionali quando riconosce il comando del sito; resta disponibile una scorciatoia per aprire la fonte nel browser e riprovare se il caricamento fallisce.

## Stato

Le fonti si aggiornano in modo indipendente: RSS, record locale Codex, meteo, crypto, azioni, Navidrome e voli hanno stati separati. La mappa mostra la griglia meteo animata come previsione di modello e i voli ADS-B disponibili; le webcam si aggiungono con `webcams.json` e possono sostituire temporaneamente la TV. I canali TV ufficiali sono predisposti, ma la riproduzione effettiva può dipendere da cookie, geoblocchi e policy del sito. Per i mercati azionari serve una chiave Twelve Data; per le riproduzioni Navidrome servono le credenziali locali del server. I limiti osservati e le fonti sono descritti in [`docs/ricerca-fonti.md`](docs/ricerca-fonti.md); l'avanzamento punto per punto è in [`docs/avanzamento.md`](docs/avanzamento.md).
