# Omarchy Control Room

Dashboard desktop Qt Quick/C++ per Omarchy. Mostra notizie, dirette e webcam, meteo, mercati, Codex e Navidrome. L'app si apre manualmente e segue la palette Omarchy attiva.

## Avvio

```bash
./bin/build
./build/omarchy-control-room
```

Installazione nel profilo utente, se serve il launcher nel PATH:

```bash
cmake --install build --prefix ~/.local
```

Il player video passa a schermo intero con **F11** o il pulsante nel pannello TV; **Esc** torna al dashboard. Il tasto **?** mostra le altre scorciatoie.

Per compilare ed eseguire i test del progetto: `./bin/test`. Per una preview grafica usare `omarchy agent look app`.

## Configurazione locale

Le configurazioni personali stanno in `~/.config/omarchy-control-room/` e non vanno aggiunte a Git:

- `sources.json`: feed RSS, chiave Twelve Data e impostazioni Navidrome. Usare `config/sources.example.json` come schema.
- `webcams.json`: webcam HTTPS abilitate. Usare `config/webcams.example.json`; `sourceType` può essere `page` oppure `hls`.

RSS e webcam forniti dall'utente, credenziali, chiavi e dati di ascolto restano fuori dal repository. Il percorso del record Codex locale è letto direttamente dal plugin Omarchy.

## Struttura

- `src/`: interfaccia Qt Quick, backend asincrono, tema e traduzioni.
- `map/`: mappa MapLibre/OpenFreeMap con overlay meteo e voli.
- `player/`: pagina locale per riprodurre flussi HLS.
- `config/*.example.json`: soli esempi senza credenziali personali.
- `bin/build`, `bin/test`: build e test del progetto.
