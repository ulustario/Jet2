# Bootstrap sintetico: costruttore originale, senza dati commerciali

## Cosa viene provato

Il primo file obbligatorio letto da `CMusashi::Init` è `D:\Media\Font\TNRoman.bin`: 96 record di 16 byte (u/v/width float LE, DWORD spare), seguiti da 128×128 pixel alpha a 2 bit (4096 byte). Totale minimo **5632 byte**, espansione alpha 16 KiB. Prima il caricatore copiava i float LE direttamente e accettava file corti. Il fixup `native32_boot.py` verifica il prefisso intero e il risultato di ReadBytes, decodifica campi LE in float nativi senza accessi disallineati, rifiuta NaN/coordinate non valide e pubblica il font solo dopo decodifica completa. Non altera i percorsi o dati desktop.

`generate_boot_font.py` crea tre fixture nuove, deterministiche e interamente sintetiche: atlas non leggibile con i quattro valori di alpha, metrica nota; una copia tronca di un byte; una copia con NaN. Non riproduce glifi, artwork, interfacce o registrazioni di gioco. Le dimensioni derivano dal codice decompilato, non da file di gioco. Manifest SHA256 accompagna i file.

Il target `jet2_360_synthetic_boot` usa il vero costruttore **CActMan**, che esegue il vero CMusashi::Init e inizializza math, controller, font, draw factory, shader, gamma, mixer ADX e vertex buffer. Verifica realmente due render target allocati da CTextureSlots, il font e texture 128×128, e la creazione di tutti gli shader object. Controlla che il vero CreateFont rifiuti entrambi i file malformati. Esegue il teardown originale; il PASS finale viene emesso soltanto dopo uscita pulita. Non simula backend o ritorni di successo.

Si ferma **prima** di `CActMan::Init()` (CActRoot: file manager, ActSequence, sound managers, FadeManager), prima di RunFrame/Present e del caricamento title/stage. Non è boot al menu, né benchmark grafico. Backend offscreen reale distinto da WSI fisica. La lista shader object non attesta che ogni shader sia stato renderizzato; i test GPU separati lo verificano.

## Carico rappresentativo del bootstrap

Valori ricavati dal codice originale (non stime di stage giocato):

| Risorsa | Quantità | Memoria logica |
|---|---:|---:|
| Metriche font | 96 | 1536 B |
| Atlas font 2 bit / 8 bit | 128×128 | 4096 B sul file, 16384 B alpha espansa |
| Texture slots configurati | 500 | tabella + slot, non 500 texture allocate |
| Materiali configurati | 4096 | capacità, non numero di draw |
| Matrix stack | 16 | dimensione richiesta dal main |
| Vertex shader object | 153 | 108 model/layer/paint + 16 outline/shadow + 18 giza + 9 plain + batch + shock ring |
| Pixel shader object | 11 | creazione reale durante Init |
| Render targets iniziali | 512² e 128² | 557056 B se 2 B/texel; 1114112 B se 4 B/texel. Footprint reale dipende da formato, tiling e allineamento. |
| Guest framebuffer | 640×480, 2 backbuffer, 16-bit richiesti | 1228800 B colore nominale, esclusi depth/stencil e risorse backend |

Sono dimensioni di lavoro reali del costruttore, ma il frame di gioco ha molti più oggetti e dati. Per workload sintetici di stage, separare geometria visiva, collisioni semplificate e binari grind come spiegato dall'autore del [ModTool JSRF](https://github.com/neodoso/JSRF_ModTool) nella [guida exporter](https://jsrf-inside.blogspot.com/2022/07/creating-levels-for-jsrf-overview.html). Non sono stati verificati conteggi assoluti degli stage commerciali. Non inventare numeri presentandoli come misurati; le fixture low/medium/stress degli agenti data/render sono **stime sintetiche scalabili** e non riproduzioni della città.

## Uso e criteri PASS

Configurare la stessa directory CMake degli archivi veri descritti in [ENVIRONMENT.md](ENVIRONMENT.md), aggiungendo `-DJET2_BUILD_SYNTHETIC_BOOT=ON`, V4X/pack shader con present, SDL3. Si può lasciare `JET2_LINK_BOOTSTRAP=OFF` per costruire soltanto questo harness. Eseguire:

```bash
cmake --build "$GAME_BUILD" --target jet2_360_synthetic_boot_bundle
```

Artefatto da conservare: directory `$GAME_BUILD/synthetic-boot/` intera, con XEX, `Media/Font/` e manifest. Avviare XEX del bundle (non spostarlo da solo) in Xenia headless GPU software/apu xaudio2. Marker previsti:
- `JET2_SYNTHETIC_BOOT shader objects VS=153/153 PS=11/11`;
- `JET2_SYNTHETIC_BOOT PASS: original constructor, font/RT, shader objects, native audio/input and shutdown` e uscita guest pulita.

**Prima verifica su host:** helper agganciato al codice staged originale e test del decoder host ASan/UBSan riusciti (LeakSanitizer disattivato perché incompatibile con sandbox); 5632 B generati da Python; TU harness compilata in oggetto host reale.

**Risultati guest.** Il [boot della campagna 28](https://github.com/ulustario/Jet2/actions/runs/52806162208/artifacts/18265160184) ha completato il costruttore, l’inizializzazione audio e input, la creazione degli shader e la chiusura con stato 0. La [campagna 29](https://github.com/ulustario/Jet2/actions/runs/52808556069) ha verificato setup3 e visibilità. La [campagna 30](https://github.com/ulustario/Jet2/actions/runs/52811005195) ha verificato il caricamento CMD45, l’attesa di 60 tick e il rilascio CMD59.

**Batch 33.** Il [test delle risorse sintetiche CMD73](https://github.com/ulustario/Jet2/blob/a18e265a8719568cbde6ab898b88c2cbd99efec4/ports/xbox360/game_build/test_player_spawn_fixture.cpp) verifica sul computer di compilazione gli otto comandi, i flag da `0x1B0` a `0x1B7` e lo slot 4. L’esecuzione di CMD73 e CMD77 sul target rimane da dimostrare. Vedi il [registro delle campagne](../PROGRESS.md).

**Batch 34.** Dopo setup3 il [test del pavimento](https://github.com/ulustario/Jet2/actions/runs/52818542326/job/163500666402) e il [test del frame](https://github.com/ulustario/Jet2/actions/runs/52818542326/job/163500666569) sono riusciti in due XEX distinti con dati sintetici. Il primo verifica due impatti e tre casi negativi. Il secondo controlla la visibilità e le catture 640×480. Il [test dello script](https://github.com/ulustario/Jet2/actions/runs/52818542326/job/163500666478) copre caricamento e rilascio, senza eseguire CMD73.

**Batch 35, integrazione.** [Eseguibile separato](https://github.com/ulustario/Jet2/blob/611402adc6993918cbee0f29ef6f5a3d3f1b35b9/ports/xbox360/game_build/SYNTHETIC_PLAYER_SPAWN.md) per CMD45/52/73, attesa, CMD77, seconda attesa e CMD59/66. La [prova](https://github.com/ulustario/Jet2/actions/runs/52821595772) usa solo geometria, pose e banchi silenziosi sintetici. Il controllo legge i flag di missione, la gerarchia e lo stato fisico senza chiamare direttamente il costruttore dell'attore. Nessun disegno dell'attore o input esterno.

**Batch 35, esito e batch 36.** [Crash durante la copia del collider](https://github.com/ulustario/Jet2/actions/runs/52821595772/job/163511142126) dopo il caricamento. Nel [batch 36](https://github.com/ulustario/Jet2/actions/runs/52824094041) si verifica l’indirizzo delle parti sia nel blocco condiviso sia in quello specifico prima di eseguire il tick. Si aggiungono due avvii negativi del candidato principale e il controllo positivo dei quattro file di avvio nella sequenza sintetica.

**Batch 36 e 37.** [Spawn e contatto confermati](https://github.com/ulustario/Jet2/actions/runs/52824094041/job/163520188663) dopo la correzione degli offset del collider. Crash alla rimozione nelle curve cubiche. Il [batch 37](https://github.com/ulustario/Jet2/actions/runs/52865237621) verifica allineamento e rilascio, oltre a una nuova prova indipendente del ciclo video durante Init. Il superamento dei test di apertura dei file non certifica il contenuto di livelli o missioni.

**Batch 37 e 38.** [CMD73 e CMD77](https://github.com/ulustario/Jet2/actions/runs/52865237621/job/163658933736) completati su PowerPC. Verificate le tre curve cubiche e le risorse rilasciate dopo la seconda attesa. Il [test WSI](https://github.com/ulustario/Jet2/actions/runs/52865237621/job/163658933651) fallisce nel riempimento della LUT su Xenia. Nel [batch 38](https://github.com/ulustario/Jet2/actions/runs/52866370265) sono distinti il test di ActionExec a cache vuota, quello di RunFrame con acquisizione e quello per Xbox 360 con interrupt reali.

**Batch 38 verificato.** [Sequenza a cache vuota](https://github.com/ulustario/Jet2/actions/runs/52866370265/job/163662729852) fino alla registrazione di CFileLoader e di due texture 4×4. [RunFrame offscreen](https://github.com/ulustario/Jet2/actions/runs/52866370265/job/163662729885) fino all’ingresso in StartBuildCache con sei presentazioni e lettura finale nera a 640×480. La [prova separata di CStage](https://github.com/ulustario/Jet2/actions/runs/52866370265/job/163662729983) ha verificato la geometria visibile e nascosta. [Pacchetto WSI per console](https://github.com/ulustario/Jet2/actions/runs/52866370265/artifacts/18289083156) compilato, esecuzione fisica da verificare.

## Progressione

1. Font e costruttore reale fino a shader/RT/audio iniziali.
2. CActRoot e file manager reali, prima title/logo, poi sequenza sintetica (dati ben formati senza artwork).
3. Fixture algoritmica di stage/mission, limiti/update/draw e prove scalabili.
4. Solo con copia legittima locale, caricamento e verifica di gameplay reale, compatibilità, audio e salvataggi.
