# Jet2 / JSRF — port nativo Xbox 360: rapporto di avanzamento

**Aggiornato:** 30 dicembre 2026, 17:28 CET. Documento vivo, da aggiornare a ogni consolidamento distinto di codice o risultato verificato.

## Obiettivo e perimetro
Portare Jet Set Radio Future, tramite il progetto Jet2 e il riferimento Jet2Decomp, a un eseguibile **nativo PowerPC Xbox 360**, preservando l'esperienza originale (risoluzione logica 640×480, 4:3, cadenza originale). Il primo traguardo è un gioco completo e stabile, non una raccolta di test. Le eventuali opzioni migliorative saranno studiate ma non implementate prima della stabilità e di una decisione separata; nessuna risoluzione interna o di uscita oltre 1920×1080.
- [Fork di lavoro](https://github.com/ulustario/Jet2/tree/xbox360-port); [upstream](https://github.com/2Jet2Set/Jet2); [Jet2Decomp](https://github.com/2Jet2Set/Jet2Decomp) (submodule fissato a `c4180434eeacf7bfb69ad82a97c52793a5bdaa8d`).
- Il ramo principale resta invariato. Si usano runner standard GitHub Actions, non macchine a pagamento o workstation del proprietario. Nessun dato del gioco o ISO è incluso; i test usano fixture sintetiche e codice pubblico, e per i collaudi completi occorrerà una copia originale legittima locale.
- [Proposte di opzioni future, solo studio](https://github.com/ulustario/Jet2/blob/xbox360-option-design/ports/xbox360/OPTIONAL_IMPROVEMENTS.md).

## Stato attuale confermato

Ultima campagna [52789979872](https://github.com/ulustario/Jet2/actions/runs/52789979872), [commit 649ff313](https://github.com/ulustario/Jet2/commit/649ff31355bc7e43da6a3dfd626dd93724d25479): audit shader riuscito; 18 job Xenia indipendenti riusciti. Core, loader e renderer precedentemente compilati sono confermati; il gate hardware integrato è ora effettivamente tentato e resta bloccato in compilazione dell'input legacy e costanti ABI. **Il gioco completo non è ancora collegato né avviato.** Tutte le 410 unità originali non filler sono assegnate ai provider: 282 core + 2 overlay matematici (284 compilati), 61 dati originali + supporto e alias, 15 renderer, 47 audio, 5 bootstrap. La copertura dell'inventario non equivale a compilazione riuscita. Il ramo principale resta invariato.

| Area | Stato verificato | Lavoro residuo |
|---|---|---|
| Toolchain | Compilatore PowerPC xsdk, XEX big-endian a 32 bit compilati e avviati su Xenia; cache ripristinata in circa 5 s in una build precedente | mantenere toolchain fissata, riproducibile; collegamento finale |
| Core | 282 unità originali + 2 overlay matematici (284) compilati sul target; test effettivo Xenia su funzioni di gioco, matematica, regioni, ABI e logica | archivi finali, simboli e avvio |
| Endian | Toolkit letture esplicite LE/BE, buffer troncati e disallineati; test PowerPC per percorsi, modelli, stage, mesh, mappe, missioni, icone, cache, garage | compilazione gruppo loader effettivi riuscita nella campagna 21; collaudo con asset reali e integrazione bootstrap ancora necessari |
| Memoria / OS | Xenia: memoria, ownership, diagnostica, filesystem, lettura/scrittura, salvataggi, storage, ABI; prova integrata servizi nativi PASS | vita dei file, pressione descriptor, I/O e handle verificati nei test di servizi nativi; integrazione completa residua |
| CPU / SIMD | conversioni native, matrici, geometria e skinning testati; hash CPU nativo PASS su Xenia | replay stock e vertex bridge verificati; prova integrata di clock preinit e compatibilità completa |
| Grafica | Vulkan4Xenon 1.0; pipeline, triangolo, BGRA/BC1/2/3, profondità e trasparenza, shader offline. Device Draw e composizione reali con confronto pixel su Xenia | pipeline/shader residui, stencil, GPU fisica/WSI; cache e riuso a memoria limitata |
| Audio e controller | 48 kHz, stereo/5.1, controller, RIFF; mixer reale già verificato in un run precedente, codec ADX e WXCI reali PASS su Xenia nell'ultimo run | archivio audio/input step 112 non ancora compilato; inizializzazione reale CreateSoundSystem→StartADX e risorse reali |
| Gioco completo | **NON ancora avviato** | disco locale, bootstrap completo, link XEX, menu/title, ingresso in scena e gameplay reale, test regressione e console reale |

## Prove e cronologia verificabili
- [52765333356](https://github.com/ulustario/Jet2/actions/runs/52765333356): 47 sorgenti originali + 5 bootstrap compilati, 24/27 prove guest passate; 3 errori relativi agli indici GPU (da non interpretare come guasto su hardware reale).
- [52766365531](https://github.com/ulustario/Jet2/actions/runs/52766365531): percorso degli shader noto; mixer Frame reale con worker, stereo e 5.1.
- [52768385216](https://github.com/ulustario/Jet2/actions/runs/52768385216): fallback espansione fedele geometria (2448 pixel, confronto profondità/alpha), Device e package shader, loader di Boot/Garage, icone, storage audio, salvataggio.
- [52770368316](https://github.com/ulustario/Jet2/actions/runs/52770368316): 229+5 unità PowerPC; [log core Xenia](https://github.com/ulustario/Jet2/actions/runs/52770368316/artifacts/18248893510); [Device Draw](https://github.com/ulustario/Jet2/actions/runs/52770368316/artifacts/18249203543) 4096 pixel; [composizione](https://github.com/ulustario/Jet2/actions/runs/52770368316/artifacts/18250535564) 5632 + 3808 controlli, zero errori; [servizi nativi](https://github.com/ulustario/Jet2/actions/runs/52770368316/artifacts/18250185978) nove marker; [gameplay dati](https://github.com/ulustario/Jet2/actions/runs/52770368316/artifacts/18249569157); [hash nativo](https://github.com/ulustario/Jet2/actions/runs/52770368316/artifacts/18248874260); [codec ADX](https://github.com/ulustario/Jet2/actions/runs/52770368316/artifacts/18249487488) e [WXCI](https://github.com/ulustario/Jet2/actions/runs/52770368316/artifacts/18249367981). Audit shader: 191 voci sorgente, 182 SPIR-V unici, zero errori, 268 programmi vertex/pixel baseline Xenos conosciuti verificati. 47 programmi hash-only richiederanno dati legittimi locali. Gli artefatti Actions hanno scadenza, i link ai commit e alle run restano riferimenti storici.
- [Xenia Canary verificato (Release)](https://github.com/ulustario/Jet2/releases/tag/tools-xenia-canary-1abdb0b) — pacchetto ufficiale con checksum/licenza. WARP Windows e Vulkan software Linux sono stati verificati con prove; offscreen sintetico non dimostra l'uscita TV reale.

### Campagna 17 (09af2ca), 30 dicembre 2026
- [Core PowerPC](https://github.com/ulustario/Jet2/actions/runs/52774398038/job/163350692021) superato, 279 unità originali + 5 matematiche. Inventario renderer compilato, configurazione di link del main hardware riuscita.
- [Servizi nativi integrati](https://github.com/ulustario/Jet2/actions/runs/52774398038/artifacts/18249814211) verificati direttamente: log guest exit0, nuova prova `XENON_ASYNC PASS` (lettura parziale/EOF, callback, thread chiamante, overlapped, pausa cooperativa), più servizi già verificati.
- [Diagnostica compatta](https://github.com/ulustario/Jet2/actions/runs/52774398038/artifacts/18250597672): blocco reale CPlayDemo `__asm nop`, incompatibilità header kernel/Windows nel display, tre errori C++ audio e guardia Git shallow nel mixer. Correzioni isolate in preparazione; alcune già salvate nei rami tecnici. **Non c'è ancora l'XEX completo.**
- [Device Draw/riuso](https://github.com/ulustario/Jet2/actions/runs/52774398038/artifacts/18250418734): 4096 pixel zero errori; pipeline e sampler ciascuno 1 hit/1 miss, un'allocazione UBO da 256 byte; [stencil](https://github.com/ulustario/Jet2/actions/runs/52774398038/artifacts/18251646580): 4096 pixel zero errori, depthFail e maschere verificati. Entrambi exit0.
- Nuovi test sintetici: stress dati su oltre un milione di vertici/indici, stress CPU 279648 visite oggetti e 2048 operazioni heap, font deterministico, ADX numerico file/codec/mixer. I rispettivi test host sono documentati; il nuovo collaudo PowerPC/Xenia resta da fare.

### Campagna 18 (e8b35461)
- [Run 52778495201](https://github.com/ulustario/Jet2/actions/runs/52778495201): staging fallito prima del core a causa di un overlay audio; corretto nella campagna 19. Test indipendenti confermati: [scene correctness](https://github.com/ulustario/Jet2/actions/runs/52778495201/artifacts/18252916725) 230418 pixel, errori0; [scena busy](https://github.com/ulustario/Jet2/actions/runs/52778495201/artifacts/18252662380) 672 draw, 164544 triangoli, hash deterministico; [stress CPU](https://github.com/ulustario/Jet2/actions/runs/52778495201/artifacts/18251982780) 144 frame, 279648 visite oggetti, 2048 operazioni heap concorrenti, 24 MiB VM; [fixture asset](https://github.com/ulustario/Jet2/actions/runs/52778495201/artifacts/18253231447) oltre un milione di vertici e 71 MB simultanei, 8 marker PASS; [mixer reale](https://github.com/ulustario/Jet2/actions/runs/52778495201/artifacts/18253840023) quattro percorsi stereo/5.1 LE/native. [Hardware display](https://github.com/ulustario/Jet2/actions/runs/52778495201/artifacts/18253071214): XEX nativo ed espanso compilati, non eseguiti su console reale.

### Campagna 19 (2bb862fb)
- [Run 52780564019](https://github.com/ulustario/Jet2/actions/runs/52780564019) e [log diagnostici](https://github.com/ulustario/Jet2/actions/runs/52780564019/artifacts/18253317131). Staging e core confermati; test guest effettivi: 64 bit compare, MMath/MMATRIX/CollisionPlane, parser dichiarazioni vertici, vertex bridge, MeshLists con layout desktop originale, XGraphics texel. 24 job Xenia indipendenti verdi. [Cache geometrica](https://github.com/ulustario/Jet2/actions/runs/52780564019/artifacts/18252808951) 16384 pixel, 2 hit, 3 miss, 197064 byte, zero errori, exit0; scena busy 672 draw /164544 triangoli e hash stabile. I tempi WARP non rappresentano il frame rate dell'Xbox 360.
- Errori compilazione puntuali: `PlayerFileLoaders.cpp:834,854` indice i fuori scope; `FileManager.cpp:227` FILE_BEGIN non dichiarato; `CStageSoundQueue.cpp:63` narrowing di -1 a UINT. Sono in correzione nei rami isolati. Nessun XEX completo verificato.

### Campagna 20 (670db96f)
- [Commit integrato](https://github.com/ulustario/Jet2/commit/670db96fa9cadc832ceb057c8931b624c26c544d) pubblicato sul ramo di sviluppo. Tre errori puntuali corretti: sentinel signed/unsigned, costanti FILE_* nell'ABI, contatori loop locali. Verifiche host: inventario/staging effettivi con submodule fissato e copertura **410/410**; YAML e diff validi. Compilazione PowerPC in attesa di verifica.
- Include chiusura cooperativa mixer e capture con join prima del teardown (fallisce in modo esplicito senza liberare memoria in uso), replay deterministico stock con clock per ActionExec e separazione Present, cache decoded geometria esatta limitata a 8 MiB con oracolo multistream FVF, telemetria fisica opt-in. Nuovi marker da confermare: JET2_MIXER_SHUTDOWN_PROBE_PASS, JET2_NATIVE_STOCK_REPLAY PASS, JET2_NATIVE_STOCK_LOGIC_CLOCK PASS, XENON_FILE_PRESSURE PASS, NATIVE DECODE CACHE PASS. Tutti i test host/compile non sono equivalenti al guest target.

### Esito campagna 20 e avvio campagna 21
- [Run 52784609547](https://github.com/ulustario/Jet2/actions/runs/52784609547): 26 job Xenia riusciti, audit shader riuscito; builder fallito prima del vero link. [Diagnostica](https://github.com/ulustario/Jet2/actions/runs/52784609547/artifacts/18255638195): un solo errore loader in CMission.cpp (offset .p >0 in confronto con intero), PlayerSounds.cpp token pointer/int. Correzioni isolate e verificate sintatticamente sull'effettivo staging, confluite in [d7090948](https://github.com/ulustario/Jet2/commit/d7090948cfb0ff8e6ead0bcfa8c1720edaaa53d7); nuova compilazione richiesta su ramo di sviluppo.
- [Servizi nativi](https://github.com/ulustario/Jet2/actions/runs/52784609547/artifacts/18255301998) **14 PASS, guest exit0**; descriptor peak32, 12 cicli esaurimento/recupero, 32 thread con handle duplicati e bilanciamento finale esatto. [Arresto mixer](https://github.com/ulustario/Jet2/actions/runs/52784609547/artifacts/18255237904) queued7 stopped8 after8 joined1 again1 final1, PASS guest exit0.
- [Replay stock](https://github.com/ulustario/Jet2/actions/runs/52784609547/job/163387451613) quattro hash esatti host/guest `955190ea1e17f173 accb88f3be853413 4b39f9d39f2983f3 33ad94bf4596ea75`, guest exit0; [vertex bridge](https://github.com/ulustario/Jet2/actions/runs/52784609547/job/163387447966) cache vertex hits2/misses3 index hits1/misses3 bytes348, PASS e exit0. La fixture usa confini sintetici e funzioni originali selezionate: non è gameplay completo né FPS hardware.

## Campagna 21 — 30 dicembre, 17:12 CET
- [Run 52786627024](https://github.com/ulustario/Jet2/actions/runs/52786627024): core, loader nativi effettivi (step 80), renderer (81), CRI/ADX (110) compilati; solo archivio audio/input (112) fallito. 18 job Xenia eseguiti e riusciti. Le prove grafiche non selezionate in questa campagna restano distinte da quelle riuscite nelle campagne precedenti.
- [Diagnostica compatta](https://github.com/ulustario/Jet2/actions/runs/52786627024/artifacts/18257120499); collegamento finale hardware non ancora tentato in questo run. Il log riporta tre diagnostiche in due punti: `CStreamSound.cpp:685` (`GetTickCount` non dichiarato) e `RiffReader.cpp:1055` (due accessi all'implementazione privata `_Mynode` dell'iteratore VC7). Correzione in corso; va verificata sulla toolchain PowerPC.

## Campagna 22 — 30 dicembre, 17:25 CET (esito verificato)
[Run 52789979872](https://github.com/ulustario/Jet2/actions/runs/52789979872): audit e tutti i 18 job Xenia selezionati riusciti. Il gate integrato ora viene eseguito (step 127) ma si ferma ancora in compilazione delle unità legacy, prima del linker effettivo. Gli errori RIFF/clock della precedente campagna sono superati. [Diagnostica](https://github.com/ulustario/Jet2/actions/runs/52789979872/artifacts/18258445310): mancano tipi e API controller legacy Xbox (`XINPUT_*`, `XInputOpen/Close/GetState/SetState/Poll/GetCapabilities`, `XInitDevices`, `XGetDeviceChanges` in CGamepad/CDirectInput8) e tre costanti ABI di sincronizzazione (`TYPE_E_BUFFERTOOSMALL`, `WAIT_IO_COMPLETION`, `WAIT_ABANDONED_0` in CEventGroup). Correzioni assegnate; nessun errore di linker o XEX del gioco ancora osservabile.
- [Commit integrato 649ff313](https://github.com/ulustario/Jet2/commit/649ff31355bc7e43da6a3dfd626dd93724d25479): [correzioni audio](https://github.com/ulustario/Jet2/commit/ae8fc8c4e86a4b91befb35644aa78e4ab544ff56), dichiarazione del clock effettivo in header comune, iteratori standard con sentinella della lista al posto di accessi privati VC7. Verifiche di staging e sintassi host completate (RiffReader rigorosa; stream con permissività soltanto per ABI LP64 host preesistente, nessuna modifica dei flag PPC). Esito PowerPC da verificare.
- [Correzione CI](https://github.com/ulustario/Jet2/commit/4632d450209a025a82f38d10416fb91322bcc533): il collegamento hardware era condizionato erroneamente a un cambiamento GPU. Ora dipende direttamente dal pacchetto shader verificato ripristinato, senza duplicare i test grafici non interessati. YAML e condizioni downstream validate. Nessun XEX del gioco confermato.
 
## Prossimo gate di inizializzazione (ramo isolato)
- [d210bff3](https://github.com/ulustario/Jet2/commit/d210bff3633727599ffd8889f4a83dd794651680) aggiunge un percorso distinto dal test del costruttore: fixture sintetiche per Progress, font e SYS bank 8, `CActMan::Init` e sequenza reale fino a `CTextRenderer` e prima di `StartBuildCache`. Decoder originali verificati con ASan/UBSan, incluse fixture troncate; sintassi TU host riuscita, gate PowerPC/Xenia ancora da provare. [Dossier](https://github.com/ulustario/Jet2/blob/d210bff3633727599ffd8889f4a83dd794651680/ports/xbox360/game_build/SYNTHETIC_SEQUENCE.md). Non è un titolo completo né una prova di asset reali.

## Errori aperti e prossima campagna
- Integrare l'adattatore API controller/input legacy sul provider XAM esistente e le costanti di sincronizzazione; testare e ritentare il gate hardware. Analizzare soltanto errori effettivi rimanenti. Test host e guest distinti.
- Collegare l'eseguibile completo, produrre artefatti riproducibili e smoke hardware. Poi testare schermata titolo, navigazione, salvataggi, caricamenti, missioni, continuità audio, prestazioni e stabilità sui livelli con copia originale autorizzata. Rilasciare solo dopo collaudo; preservare sorgenti e cache selettiva.

## Dossier per area
- [Formati binari, endian e asset](progress/ENDIAN_ASSETS.md)
- [SIMD, matematica e flusso renderer](progress/SIMD_RENDER_FLOW.md)
- [GPU, shader, display e test pixel](progress/GPU.md)
- [Build e core originale](progress/BUILD_CORE.md)
- [Ambiente riproducibile: prerequisiti, versioni, comandi e cache](progress/ENVIRONMENT.md)
- [CPU, memoria, servizi e I/O](progress/CPU_MEMORY.md)
- [Audio e input](progress/AUDIO_INPUT.md)
- [Port esterni e profili sintetici di carico](progress/REFERENCES_WORKLOAD.md)
- [Analisi di riuso del port nativo Xbox 360](progress/PORT_REUSE.md)
- [Avvio sintetico del costruttore originale](progress/BOOT_SYNTHETIC.md)
- [Stress CPU e memoria](progress/CPU_STRESS.md)
- [Criteri di qualità, integrazione e rilascio](progress/QUALITY.md)
- [Ricerca tecnica continua: port, toolchain e infrastruttura](progress/RESEARCH.md)

Questo documento è l'indice ufficiale di avanzamento: non usa percentuali arbitrarie basate sul semplice numero di sorgenti.
