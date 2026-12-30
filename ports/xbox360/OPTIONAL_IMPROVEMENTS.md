# Opzioni future del port Xbox 360 — analisi, non implementazione
Data: 30 dicembre 2026. Decisione: completare e collaudare prima JSRF fedele all'Xbox originale. Tutte le migliorie sotto sono **opzionali**, disattivate in modalità Originale. Questa nota non modifica codice, asset, gameplay o pipeline di build.

**Vincolo esplicito: massimo 1920×1080 (1080p) per render interno e output; nessun preset o render scale deve oltrepassarlo.**

## Preset e menu
Riusare il menu già esistente in `src/JSRF/Menu/PauseSettings.cpp` (HostGraphicsHidden/Locked/Change/Text), OptionsPage/RoboyMenuFull, `host/video.h` e la logica di `host/window.cpp`, con provider di capacità specifico Xbox 360. Non adottare automaticamente i default PC recenti (logic=240, AF16, MSAA4, draw distance 10000).

| Preset | Parametri proposti (da verificare) |
| --- | --- |
| Originale (default) | Raster/proiezione originale 640×480 logico, tick originale da confermare (riferimento 60 Hz), farplane 5000, distanza oggetti 500, AF1, MSAA1, comportamento boost, HUD e audio originali. Output TV scalato senza modificare la simulazione. |
| Migliorato | Rendering 720p nativo 1x, AF2/4, eventualmente correzione aspect ratio/HUD; solo dopo convalida su console reale. |
| Qualità | MSAA2/4, AF8/16, risoluzione più alta, distanza oggetti più elevata solo se misurata sostenibile. 1080p sperimentale, mai promessa di 60 fps. |
| Personalizzato | Ogni impostazione singola; le opzioni non supportate dal driver o dal budget sono nascoste/disabilitate. Ripristina Originale sempre disponibile. |

## Grafica
- Risoluzione interna indipendente dall'output TV; pixel/aspect corretti, letterbox se necessario, opzione widescreen con HUD sul canvas virtuale e safe area (non stretch).
- Anisotropia: il backend V4X dichiara fino a 16x; iniziare da 2/4 e misurare bandwidth. MSAA: V4X 1/2/4, non 8x. 720p BGRA8+D24S8 occupa circa 7,0 MiB raw eDRAM con 1 sample, 14,1 con 2; 1080p 1x circa 15,8. Xenos ha 10 MiB eDRAM: gli ultimi due richiedono tiling/banding e resolve corretti; il render pass profondità può rifiutare configurazioni non supportate.
- Distanza scena 5000/10000 e oggetti 500/1000/2500/5000/10000: esistono già valori nel menu PC. Abilitare su 360 solo quando clipping/fog/occlusion, CPU draw calls e GPU frame time sono misurati. Ombre originali quad/stencil: non promettere la regolazione di una shadow-map che non esiste.
- Texture opzionali esterne esclusivamente autorizzate/locali, override per key/hash/dimensioni, fallback originale se assente o non compatibile. Una RGBA8 2048² =16 MiB base e circa 21,3 MiB con mip; BC1≈2,7 MiB, BC3≈5,3 MiB con mip. Aumentare risoluzione 2× significa 4× texel. Limite/cache LRU e trim su stage exit dopo verifica ownership, mai cache illimitata. Nessun asset del gioco nel repository.

## Fluidità e CPU
512 MiB condivisi CPU/GPU, tre core/sei thread hardware: budget effettivo dopo OS e driver, framebuffer, audio, mondo, texture e margine. Profilare CPU/GPU frametime P50/P95/P99, 1% lows, missed-vblank, draw count, allocazioni/frame e peak RAM. Obiettivo primo è fluidità originale stabile; 60 fps richiede 16,67 ms/frame. Modalità fps superiore **solo** se simulation tick e render sono decoupled e si dimostrano fisica, input, collisioni, timer, animazioni e audio invariati.
- Ottimizzazioni VMX128 mirate a SkinVertices, TransformVerticesByBone, InterpolateVertices e prodotti matrice solo dove il profiler indica beneficio; riferimento scalare già validato e fallback per correttezza.
- Worker/batch deterministici, culling/LOD opzionale, evitare pop-in o differenze collisione. Cold/warm load, byte read, cache hit, decode time: ottimizzare I/O e prefetch solo con ownership/cancel provati. Nessun cambiamento runtime per queste idee nella fase attuale.

## Audio, controlli, accessibilità
- 48 kHz nativi, stereo/5.1 e selezione XAM/Auto già collaudate come probe; niente ricampionamento nuovo se non necessario. Dopo parità, eventuali preset dinamica Wide/Night e volume separato musica/FX/dialoghi previa verifica dei bus, senza clipping e senza mutare ritmo.
- Deadzone, sensibilità, curva stick, invert, rimappatura e vibrazione configurabili; conservare default originale e testare su pad fisico. Evidenziare collegamento/disconnessione.
- Sottotitoli, contrasto, scala UI e cue visivi per informazioni audio solo dove le informazioni e risorse esistono; lingua originale e selezione font/SprNorm/title/garage, nessuna traduzione imposta. Test layout e fallback per risorse mancanti.

## Persistenza e requisiti di accettazione
Separare le opzioni extra da sdData/g_options del gioco: file per la console/utente con magic/schema/size, canonical LE, CRC, validazione range e write temp+rename; versione ignota/corruzione -> Originale. Conservare il formato salvataggi originale, namespace separato e backup, round trip prima della compatibilità PC. Niente falsa attestazione firma console. Impostazioni costose: apply e rollback con timeout, ripristino Originale immediato.
1. Prima release giocabile stabile e confronto audiovisivo/giocabilità con originale, sullo stesso stage.
2. A/B per **singola** opzione, immagini e log su Xenia; prestazioni, uscita video e audio fisico su Xbox 360 reale.
3. Stress scene ricche, stage change, save/load, memoria e controller. Verificare che disattivare il miglioramento riporti esattamente il preset originale.
4. Promuovere a opzione di menu solo se correttezza, fluidità e budget sono dimostrati. Altrimenti lasciarla nascosta o sperimentale, non dichiararla funzionante.

Priorità dopo la baseline: (1) 720p/AF2–4 e HUD aspect; (2) stabilità frame/load e ottimizzazioni dimostrate; (3) MSAA/texture/draw distance; (4) 1080p e modalità avanzate solo se restano risorse. **Nessuna implementazione delle migliorie è autorizzata per ora.**
