# Fonti dati

Le richieste di rete sono asincrone. Il fallimento di una fonte conserva l'ultimo dato valido, quando disponibile, e mostra lo stato del pannello. I feed RSS indicano anche lo stato e l'orario per singola fonte.

| Area | Fonte | Note |
| --- | --- | --- |
| Meteo | [Open-Meteo](https://open-meteo.com/en/docs) | API senza chiave; condizioni e previsioni, non radar osservato. |
| Mappa | [OpenFreeMap](https://openfreemap.org/) e MapLibre | Stile Liberty, con attribuzione della mappa. |
| Traffico aereo | [ADSB.lol](https://github.com/adsblol/api) | Posizioni e campi disponibili nel feed. |
| News | URL HTTPS in `sources.json` | Immagini lette da media thumbnail, enclosure e HTML del feed. |
| Webcam | URL HTTPS in `webcams.json` | Pagine pubbliche o flussi HLS configurati dall'utente. |
| Crypto | [Binance Spot API](https://developers.binance.com/en/docs/products/spot/rest-api/market-data-endpoints) | Quotazioni pubbliche e candele. |
| Azioni e cambio | [Twelve Data](https://twelvedata.com/docs/introduction/libraries) | Richiede una chiave locale e rispetta i limiti del piano. |
| Ascolti | [Navidrome Subsonic API](https://navidrome.org/docs/developers/subsonic-api/) e database locale | Query SQLite read-only per lo storico. |
| Consumi Codex | Record locale Omarchy Agents | Letto dal percorso utente; non si copiano dati personali nel repository. |

Il player usa le pagine pubbliche ufficiali dei canali TV. La pagina YouTube ufficiale del Municipio di Codlea fornisce i flussi webcam scelti; i relativi URL sono memorizzati soltanto nella configurazione locale dell'utente.

La documentazione Codex descrive `/usage` come vista d'uso del piano/account. Questa app legge invece il record locale aggiornato dal plugin Omarchy Agents, senza chiamare API private Codex o richiedere una chiave aggiuntiva: [comandi Codex CLI](https://developers.openai.com/codex/cli/slash-commands).
