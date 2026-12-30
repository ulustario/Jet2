# Rapporto avanzamento — build e integrazione JSRF Xbox 360

Aggiornato 30 dicembre 2026. Profilo iniziale: **gioco originale**, 640×480 guest/60 Hz, WSI hardware 720p. Le eventuali migliorie sono escluse dal port iniziale (vincolo futuro: uscita massima 1920×1080). Nessun asset/ISO del gioco è incluso nei sorgenti, nei test o negli artefatti pubblici.

## Risultati verificati

| Passaggio | Verifica | Riferimento |
|---|---|---|
| Staging sorgenti deterministico e due prime TU originali | Host | `45b3ea24bc007ccc00cdb4241c277eb2b24ba94d` |
| ABI XTL e core 18 TU | Host; dichiarazioni Win32/PPC senza backend finti | `b34d8795` |
| Bootstrap vero ActMan/Action/TitleScreen/Musashi/main | 5 TU host; nessun avvio completo | `37c244aa` |
| Core 47 originali | Host compile/link/marker, 58 riferimenti bootstrap diretti esterni al core | `4370a73afc468352ae78a0a4ade5940f0cdf2ce8` |
| Core 145 + 5 math | 150/150 host real objects; archivio, linker, cinque marker | `57584bb5156bb11558b1472379fa71f7625ac3d7` |
| Core 229 + 5 math | 234 TU reali + GUID, `ld -r` host senza duplicati; 83 riferimenti diretti bootstrap forniti dal core, 41 esterni | `0df9b228302b4b870d280815e6e5d7aa9e5e6c89` |
| Primo gate PPC della fascia 229 | **Compilazione PowerPC riuscita** e XEX core test generato; non è il gioco completo | [Actions run 52770368316](https://github.com/ulustario/Jet2/actions/runs/52770368316) |
| Core stock 279 + 5 math | 284/284 host, tutte ricompilate con header stock; `ld -r`, archivio, linker, cinque marker riusciti | `c325716836a2c29bb416b08b941f65ae2ab0f1ae` |
| Main CMake e provider veri | Action/ActMan real flow compilati host, `ld -r` riuscito. Il primo full link PPC resta da verificare | `870b0b1f11607143df6bcca0e913a3575f201733` |
| 32 alias ICF originali | 31/32 host compile e aggregazione; CMRIFFFactory PPC-only per layout CSoundBuffer, previsto fix audio. Getter nativi effettivamente eseguiti e pass | `174f7a384cb78a82b75c35aa235590e773246535` |
| Integrazione coerente | Staging deterministico su checkout reale, sette flag nativi true, 279 core + 5 bootstrap + 86 native-data (54 effettive +32 alias) | `ebcd26759d98e8c7b1bbd04944c5c3165f8d5ac6` |

I cinque marker del core host confermano FRNG/KeyNames, HUD e GraphSearch, regioni, ABI XTL e math originale. Non dimostrano l'esecuzione di tutte le TU compilate.

## Architettura del primo eseguibile hardware

- `prepare_game.py --native-endian --native-renderer`: sorgenti originali + overlay specifici, senza x64 widening e senza filler x86. Correzioni deterministiche e manifest hash.
- `jet2_game_core`: 279 TU originali + 5 math reali; logica attori, player, HUD/menu originali, stage, graffito, missioni.
- `jet2_game_native_data`: 86 TU del percorso target-only (loader/endian/save, pointer cast PPC32, alias ICF). La cifra è un elenco di compilazione non ancora tutta validata sul target.
- `jet2_game_renderer`: renderer MUSASHI originale, aliases, XGraphics S3 riusato. `jet2_360_host_renderer` collega traduttore D3D8 originale con GPU effettiva.
- `jet2_game_audio` e `jet2_game_audio_cri`: middleware e game audio/input effettivi. CRI codec gate ha compilato PPC nel run 52770368316; attesa link completo delle unità C++.
- `jet2_360_native_services`: kernel, file, heap, thread, diagnostica e save reale. NoOp e alias sono emessi solo con documentazione originale verificata.
- `jet2_360_gpu`: backend Vulkan4Xenon reale, pack shader pubblico generato offline e WSI `CreateXenosDisplay(false)`. Offscreen rimane test separato, non falso display.
- `jet2_360_host_audio`: SDL-xenon statico e backend reale. `jet2_game_audio_init_probe` riusa gli archivi dello stesso build.

## Verifiche ancora richieste, in ordine

1. Compilazione PPC dell'intero gruppo native-data, renderer, audio C++, alias (incluso factory CSoundBuffer), con errori compatti per sottogruppo. Il run 52770368316 ha riportato core e codec compilati, native-data/renderer inventory in errore; dettagli da log completi. Nessun claim di PPC per 279+5 fino a nuovo run.
2. Link dell'XEX **main originale** con provider veri, senza il meccanismo desktop PARTIAL/stub. Se restano simboli irrisolti, correggere e attribuire al provider reale; non inserire ritorni zero generici.
3. Primo avvio asset-free controllato: se mancano font o game files, report esplicito, non crash; non equivale al titolo avviato.
4. Primo frame su hardware reale con risorse legalmente ottenute dalla copia dell'utente, poi menu, loading stage, gameplay, audio e salvataggi.
5. Confronto fluidità e resa del gioco originale. Solo dopo stabilità comprovata, valutare miglioramenti entro i limiti concordati.

## Risparmio build

Usare la toolchain PowerPC già in cache, non conservare cartelle temporanee da diversi GB. Configurare una sola directory CMake per core, native services, audio e link, aggiungendo target senza cambiare arbitrariamente flag di compilazione. Conservare pack shader pubblici e strumenti riusabili, artefatti stabili e log utili; ripulire artefatti superati, non cronologia o sorgenti.

## Comando di configurazione indicativo

`cmake -S ports/xbox360/game_build -B <build> -DCMAKE_TOOLCHAIN_FILE=<xsdk toolchain> -DJET2_PREPARED=<staging> -DJET2_USE_REAL_MATH=ON -DJET2_LINK_BOOTSTRAP=ON -DJET2_V4X_LIBRARY=<libvulkan4xenon.a> -DJET2_V4X_ROOT=<sorgente Vulkan4Xenon> -DJET2_SHADER_PACK_DIR=<pack con --include-present>`

Richiede SDL3::SDL3-static da SDL-xenon. `cmake --build <build> --target jet2_360_game` è il gate hardware effettivo (non verificato fino a un log riuscito). Il target `jet2_360_host_renderer_inventory` inventaria gli archivi effettivi e non copre eventuali simboli mancanti con stub.

## Limite dell'evidenza

Nessuna versione giocabile è ancora dichiarata. I numeri delle TU sono contabilizzati per gruppo e possono sovrapporsi ai test, non rappresentano una percentuale di gameplay completato. La compilazione di un XEX di probe e il suo avvio in Xenia attestano solo i blocchi effettivamente verificati.
