# Stato del progetto

## Funzioni presenti

- Dashboard con sette moduli, palette Omarchy live e interfaccia italiana.
- Player condiviso tra quattro canali informativi e webcam configurate localmente. F11 attiva lo schermo intero nell'area della finestra, lasciando libera la barra superiore di Hyprland.
- RSS asincroni con immagini da thumbnail, enclosure e HTML; ogni feed mostra stato e ora dell'ultimo tentativo.
- Quote e grafici crypto/azioni con valori numerici letti sia come numeri JSON sia come stringhe numeriche.
- Meteo Open-Meteo, mappa OpenFreeMap e voli ADS-B.
- Record d'uso Codex locale aggiornabile a mano e tramite watcher.
- Statistiche Navidrome lette da SQLite in sola lettura e riproduzioni comunicate dall'API Subsonic.

## Limiti da tenere presenti

- L'API `getNowPlaying` riporta le riproduzioni segnalate dai client; una risposta vuota significa che al controllo non risultano brani comunicati.
- La pagina YouTube del Municipio può richiedere un clic o non riprodurre il video in base al provider. L'app apre la pagina pubblica e non estrae flussi protetti.
- La disponibilità delle quote Twelve Data dipende dalla chiave e dai limiti del piano configurato localmente.
- Il meteo usa dati Open-Meteo; la mappa non è un radar osservato.
- `omarchy agent look app` non ha mostrato il canvas Qt WebEngine durante la cattura. La pagina MapLibre isolata in Paseo ha renderizzato la mappa; il rendering integrato va controllato sul desktop reale. Qt documenta una limitazione WebEngineView quando la cattura passa da `QQuickRenderControl`.

## Verifiche di questa revisione

- Build Release tramite `bin/build`.
- Anteprima tramite `omarchy agent look app` a 2560×1392 e controllo F11/Esc nel player.
- I test automatizzati non sono stati eseguiti in questa revisione.
