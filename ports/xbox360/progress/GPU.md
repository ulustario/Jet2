# Jet2 Xbox 360 — Grafica / GPU / uscita video

**Aggiornato:** 31 dicembre 2026, 00:58 CET.
**Perimetro:** renderer nativo PowerPC/Xenos, compatibilità grafica del gioco originale, test riproducibili. Questo documento non contiene asset del gioco. Le modifiche sono state pubblicate su rami dedicati; il checkpoint del coordinatore integra i delta secondo l'esito dei gate.

## 1. Stato verificato in breve

| Blocco | Stato | Evidenza e significato |
|---|---|---|
| Toolchain e XEX PowerPC | **PASS su Xenia** | XEX big-endian eseguiti. È verificato il percorso di compilazione/esecuzione, non ancora l'intero gioco. |
| Vulkan4Xenon 1.0, device/queue, memoria e readback | **PASS su Xenia** | Clear reale e 8.192 pixel verificati; poi triangolo RGB, upload e campionamento texture. |
| Texture BGRA8, BC1, BC2, BC3 | **PASS su Xenia** | Fixture sintetiche, formato nativo, alpha/readback. Non è verifica di tutti gli asset JSRF. |
| HLSL originale → SPIR-V 1.0 → Xenos | **PASS (offline e runtime fixture)** | DXC ufficiale, spirv-val e xost fissato; prova UBO/texture/sampler con shader sintetici. |
| Catalogo degli shader | **PASS su Xenia** | [Batch 33](https://github.com/ulustario/Jet2/actions/runs/52816836487/job/163495920663) con 76 VS e 116 PS, zero errori e nessuna compilazione o lettura a runtime. |
| Due frame CStage | **PASS su Xenia** | [Batch 34](https://github.com/ulustario/Jet2/actions/runs/52818542326/job/163500666569), 2 draw con regione visibile e 0 con regione nascosta. [PPM 640×480](https://github.com/ulustario/Jet2/actions/runs/52818542326/artifacts/18267999359) verificati anche localmente, 614.400 pixel identici agli attesi, bordi inclusi. |
| Geometria indicizzata in Xenia | **FAIL identificato** | DMA index 16/32-bit non disegna anche tramite SDK diretto in questa configurazione Xenia. Non è dimostrato un difetto hardware. |
| Fallback geometria espansa | **PASS su Xenia** | Stessi indici, attributi, ordine, depth e alpha; 2.448 pixel verificati. Percorso hardware indicizzato preservato. |
| Vero `gpu::Device`, risorse | **PASS su Xenia** | Clear parziale, copy/readback 4.096 pixel, lookup shader e geometria espansa. |
| Vero `gpu::Device::Submit` | **PASS su Xenia** | 4.096 pixel, geometria persistente e dinamica, UBO cambiato, guard band, 0 errori. |
| Compositore + ScaledCopy originale | **PASS su Xenia offscreen** | Compositore 3.808 pixel, ScaledCopy 5.632 pixel n=1…4, 0 errori. Non è uscita HDMI fisica. |
| Stencil, maschere, depthFailOp | **PASS su Xenia** | [Campagna 17](https://github.com/ulustario/Jet2/actions/runs/52774398038/artifacts/18251646580), 4.096 pixel verificati, zero errori. |
| RunFrame durante Init | **PASS offscreen** | [6 tick e 6 presentazioni](https://github.com/ulustario/Jet2/actions/runs/52866370265/job/163662729885) con cattura 640×480 interamente nera al sesto frame. [CStage](https://github.com/ulustario/Jet2/actions/runs/52866370265/job/163662729983) conferma separatamente 14.400 pixel rossi e 14.400 verdi nella scena di prova. |
| WSI fisica e vblank | **Timeout su Xenia. Console da provare.** | [Il riempimento della LUT](https://github.com/ulustario/Jet2/actions/runs/52865237621/job/163658933651) blocca xsdk_present_open con STATUS_IO_TIMEOUT. Il [test fisico](https://github.com/ulustario/Jet2/blob/7439abeb15549ea152d2520fcfcb31080d8fa29c/ports/xbox360/game_build/synthetic_sequence.cpp) richiede tanti flip completati quante presentazioni. |
| Riuso pipeline, sampler e UBO | **PASS su Xenia** | [Device Draw](https://github.com/ulustario/Jet2/actions/runs/52816836487/job/163495920654) registra un hit e un miss sia per pipeline sia per sampler. Una sola allocazione UBO da 256 byte. |
| Main originale del gioco | **Link riuscito** | [Candidato XEX del batch 34](https://github.com/ulustario/Jet2/actions/runs/52818542326/artifacts/18269018547) da provare sulla console con una copia locale autorizzata. |

**Distinzione importante:** molti test sopra eseguono davvero un XEX PowerPC, con driver Vulkan4Xenon e rendering emulato, e verificano readback numerico; i dati geometrici/texture usati come oracle sono **sintetici**. Non sono screenshot o prova di gameplay completo di JSRF. Windows WARP produce immagini emulando la GPU via CPU, non misura le prestazioni di Xbox 360. L'uscita fisica richiede collaudo indipendente.

## 2. Architettura e avanzamento riproducibile

- Il progetto resta il fork Jet2; non si riscrive il motore né si modifica il backend desktop. Il codice Xbox 360 separa i confini CPU/data format dal rendering.
- Driver: Vulkan4Xenon **Vulkan 1.0**, con revisioni fissate. V4X `077b5e2a6e1d2944922e1402c712b5e50bcc3740` (il manifest del pacchetto contiene i pin effettivi) e xsdk `6fc921789543ca47eb869419dfef9fac35912999`. DXC ufficiale v1.8.2505.1, validator SPIR-V 1.0, xost host compiler.
- Il renderer reale è `host/xbox360/gpu_xenos.cpp` e implementa l'interfaccia originale `gpu::Device`: texture, shader, clear/copy/read, geometry, Submit, compositor, presentazione. Il file `ports/xbox360/gpu/gpu_runtime.cmake` collega al main reale il provider e il bundle shader (non probe, non mock, non SDL grafico).
- La modalità Xenia costituisce un backend **offscreen esplicito**. `CreateXenosOffscreen(true)` non simula l'avvenuta presentazione fisica. `CreateXenosDisplay(false)` seleziona la factory hardware reale; la variante con geometria espansa è disponibile solo come confronto di collaudo.
- L'ordine di vita delle risorse è ancora sincrono: prima si verifica correttezza e si riusa la memoria in modo limitato; la successiva riduzione delle attese GPU sarà basata su fence e risorse frame-local, non sulla rimozione cieca di QueueWaitIdle.

## 3. Evidenza per traguardo

### Bootstrap, shader e texture

| Commit / risultato | Dettaglio |
|---|---|
| [a89d8a4](https://github.com/ulustario/Jet2/commit/a89d8a4b2784cdd01ad0a8d79e8fb2f1586197ea) | Vulkan device + queue e clear offscreen; readback reale 8.192 BGRA pixel. |
| [f6d263f](https://github.com/ulustario/Jet2/commit/f6d263f515dc114471df3293c3f8d0a8bdd13140) | Primo triangolo RGB con shader e verifica readback. |
| [8706191](https://github.com/ulustario/Jet2/commit/870619136a9b174bd555c99588d6ab4ab112cd58) | Upload e campionamento texture BGRA8/BC1/BC2/BC3 nativi. |
| [9f21602](https://github.com/ulustario/Jet2/commit/9f21602460d600009e0e78ba65747b90c16d9d77) | Conversione HLSL effettiva: combined image/sampler, UBO b0/b1 e SPIR-V 1.0. |
| [9aab063](https://github.com/ulustario/Jet2/commit/9aab063b95e9817606ac9b352ede97a61a1b27d4), [c3c8450](https://github.com/ulustario/Jet2/commit/c3c8450ff9f44bf3d6709237c1219d0b57b24709) | `host/textures.cpp`: lettura numerica LE esplicita, emissione byte BGRA, Solid(alpha) per byte, DXT raw lasciato in LE; fast path desktop conservato. |

I test Xenia di triangolo, texture, HLSL e conversione byte sono risultati verdi anche nel [run 52770368316](https://github.com/ulustario/Jet2/actions/runs/52770368316) (job separati xenia-triangle, xenia-texture, xenia-hlsl e xenia-texturebytes). Il run contiene altri job del progetto: un esito globale rosso non significa che questi gate grafici siano falliti.

### Indici, profondità e blending

1. [Geometria indicizzata f8696f8](https://github.com/ulustario/Jet2/commit/f8696f8a73e0c9ab326e5445357775e205de24ae), [run 52763032693](https://github.com/ulustario/Jet2/actions/runs/52763032693): il draw resta nero, la zona controllo ciano è corretta; 912 errori. Oracle invariato.
2. [Diagnostica 483a295](https://github.com/ulustario/Jet2/commit/483a2958398e2fd1dece3d6ed39d6b6dcc16b8f6), [run 52764290794](https://github.com/ulustario/Jet2/actions/runs/52764290794): nonindexed 496 pixel verdi; indexed anche con depth OFF/ALWAYS e uint32 resta zero. Non è un problema di clear/depth/cull.
3. [Index diag d874c83](https://github.com/ulustario/Jet2/commit/d874c83fdb158f217a34860dbd4145d3a03127ee), [run 52765333356](https://github.com/ulustario/Jet2/actions/runs/52765333356): buffer nativi/LE, firstIndex e bind offset differenti non risolvono (16/32 bit zero pixel).
4. [SDK diretto fc382b0](https://github.com/ulustario/Jet2/commit/fc382b0315af92e69860e2561ec7c4f5910031c5), [run 52766365531](https://github.com/ulustario/Jet2/actions/runs/52766365531): auto-indexed 496 verdi, 0 errori; uint16 e uint32 0 verdi, 784 errori ciascuno, anche senza V4X. Evidenza confinata a Xenia/SDK e backend WARP usato: **non** dichiarare difetto fisico.
5. [Fallback cd40ba7](https://github.com/ulustario/Jet2/commit/cd40ba7211977864125b035a058c5abdee67664f): espansione CPU degli indici in stream di vertici dense ATTR float4, con controllo bounds/offset/base e divieto se lo shader legge VertexIndex. [Run 52768385216](https://github.com/ulustario/Jet2/actions/runs/52768385216): **2.448 pixel, errors=0**, depth rejection e alpha blend risultano corretti. Artefatto PPM: [18248037708](https://github.com/ulustario/Jet2/actions/runs/52768385216/artifacts/18248037708).

Il percorso nativo hardware resta quello indicizzato; non si sostituiscono gli indici globalmente né si cambia endian a caso. Il fallback ha costo CPU/memoria maggiore e sarà rivalutato su hardware reale.

### Catalogo nativo degli shader reali del gioco

[Audit 21e9dbb](https://github.com/ulustario/Jet2/commit/21e9dbb2ee6381ec343e2fa1209d7d6d108d65f3) usa il vero generatore HLSL e la lista `host/shaderlist.h`. Inizialmente 11 VS fallivano con GLSL.std.450 #80 (NMax); [fix 2e9a1cb](https://github.com/ulustario/Jet2/commit/2e9a1cb2e708b798078307e41f90749b262e24ac) applica una riscrittura semantica limitata ai casi provati (costante finita, gestione NaN/zero), non sostituzione indiscriminata.

- [Run 52766365531](https://github.com/ulustario/Jet2/actions/runs/52766365531): **97/97 fixed VS, 171/171 PS baseline**, 268 abbassamenti Xenos nativi riusciti. Restano 47 hash-only VS senza bytecode disponibile; snow moderno e varianti moderne esclusi dal profilo stock.
- [Package 4b40647](https://github.com/ulustario/Jet2/commit/4b4064711983f27c54a4a6b8705f4a317d90aa32), [run 52768385216](https://github.com/ulustario/Jet2/actions/runs/52768385216): **185 sorgenti**, 75 VS + 110 PS, **176 SPIR-V unici**, 0 failures; ciascun output è verificato SHA-256. Xenia ha creato tutti i moduli usati dal gate, runtime-compilation=0/runtime-read=0/errori=0. [Artefatto pack](https://github.com/ulustario/Jet2/actions/runs/52768385216/artifacts/18248214441).
- Con il compositore e ScaledCopy, [run 52770368316](https://github.com/ulustario/Jet2/actions/runs/52770368316): **191 sorgenti, 182 SPIR-V unici, 0 failures** (185 baseline + 2 compositor + 4 scale). Audit e hashes passati; circa 5,5 MB raw per il pacchetto precedente, deduplicato, non una raccolta indefinita di shader.
- [Audit del batch 33](https://github.com/ulustario/Jet2/actions/runs/52816836487/job/163492301932) con 97 VS e 172 PS compilati, 186 sorgenti distinte e 6 varianti per composizione e scala. In totale 192 voci e 183 moduli separati. Il pixel shader di CStage è incluso nel test di lookup.
- Lookup sorgente HLSL esatta via FNV64+CRC32+lunghezza, verifica SHA sorgente/SPIR-V nella generazione, container/literals/resource mappings nel bundle C. Nessun DXC runtime su 360.

Gli shader hash-only mancanti richiedono dati del gioco da copia legittima. [Percorso cattura privata 005af5d](https://github.com/ulustario/Jet2/commit/005af5de54251e0ab5e632391327156cfcde0b93) usa `JSRF_DUMP` locale, stage-tagged e compilazione offline: impedisce catture in Actions e dentro il checkout pubblico. Il backend logga **solo** digest/stage/ATTR di sorgenti mancanti. Non vengono caricati asset, ISO o sorgenti derivati da copie private in cache, release o log pubblici.

### Device reale, compositore e ridimensionamento

- [Draw bridge 10e2ef38](https://github.com/ulustario/Jet2/commit/10e2ef3885ee71d978c2332246e126c96d48e86c): stato raster/depth/stencil/blend e sampler del vero `gpu::Draw`, material layout V4X.
- [Device ce24e923](https://github.com/ulustario/Jet2/commit/ce24e92391f18837988bc48e703a7105388daecd): classe concreta originale `gpu::Device`. [Run 52768385216](https://github.com/ulustario/Jet2/actions/runs/52768385216) verifica clear intero/parziale, copy/read 4.096 pixel, moduli shader e geometry, zero errori ([artifact 18248846381](https://github.com/ulustario/Jet2/actions/runs/52768385216/artifacts/18248846381)).
- [Device Submit 75b47ae](https://github.com/ulustario/Jet2/commit/75b47ae72222365f3616fe645523b0056bc81b1a): vera Draw, UBO, texture e geometria persistente/dinamica, guard band. [Run 52770368316](https://github.com/ulustario/Jet2/actions/runs/52770368316): **4.096 pixel, errori=0, compiled/read=0** ([artefatto 18249203543](https://github.com/ulustario/Jet2/actions/runs/52770368316/artifacts/18249203543)).
- [Compositor c451bb4](https://github.com/ulustario/Jet2/commit/c451bb44fa44a15e18f9f709de4adf8986068a64), [ScaledCopy f0d00ec8](https://github.com/ulustario/Jet2/commit/f0d00ec8fc8282de4af966962aba0c5853bca805): conserva il filtro originale (n×n tap bilineari, ordine y/x, alpha=1), niente upscale di rendering introdotto. [Run 52770368316](https://github.com/ulustario/Jet2/actions/runs/52770368316): **3.808 pixel compositor, 5.632 pixel scale n=1/2/3/4, errori=0** ([artefatto 18250535564](https://github.com/ulustario/Jet2/actions/runs/52770368316/artifacts/18250535564)).

### Profilo di prima release: gioco originale, non miglioramenti

| Impostazione | Scelta stock |
|---|---|
| Rendering interno | 640×480, 4:3, render scale 100%. |
| Logic | 60 tick/s; timing audio nativo 48 kHz separato. |
| Uscita fisica | Vulkan4Xenon 720p 1280×720 FIFO, immagine 4:3 aspect-fit 960×720 + pillarbox nero da 160 px per lato su display 16:9. |
| Risoluzione massima assoluta | 1920×1080 per tutti i render target interni e l'output, anche in future release; niente supersampling sopra 1080p. |
| Filtri e AA | AF=1 e MSAA=1 per stock; rispettare le richieste originali del gioco, non introdurre opzioni migliorative. |
| Distanze e scena | Far plane 5000, object distance 500, foschia originale, boost originale. |
| Extra | HDR, snow moderno, texture HD, free look, musica custom, overlay opzionali non abilitati. |

[Configurazione stock e host runtime c835f31](https://github.com/ulustario/Jet2/commit/c835f31eea); [aspect-fit fisico be7c986](https://github.com/ulustario/Jet2/commit/be7c9866d5fefe81631ac4d85c337ec67b5345a1), host static_assert con dimensioni e cap. Il fit avviene **solo in presentazione**, non cambia la matrice di render interna. Su display 4:3 fisico lo scaler di xsdk gestisce il proprio output; il collaudo su display reale confermerà il risultato.

### Integrazione hardware e timing

- [Provider runtime CMake 3db6b39](https://github.com/ulustario/Jet2/commit/3db6b392f55bb5788ed130aab058fda6c6fb5ab2) e factory hardware reale: collega le unità GPU e i due sorgenti C del bundle pre-generato, senza main di prova o backend falso.
- [Physical vblank 8d6f750](https://github.com/ulustario/Jet2/commit/8d6f7508b8ee1e3ceb495edcd5c6f6b31d1284e4): contatori `xsdk_present_stats` incrementati da interrupt fisico e wait bounded (clock monotono + limite iterazioni, max 1000 ms). In offscreen ritornano false; il pacing software pre-init/Xenia è esplicitamente distinto. Integrazione host target [274d8668](https://github.com/ulustario/Jet2/commit/274d8668) usa questi contatori per callback e wait ADX dopo l'apertura reale del display. L'API scanline esatta non è pubblicamente esposta da xsdk pinned: non si inventa un raster hardware.
- [Hardware smoke daa4ff1](https://github.com/ulustario/Jet2/commit/daa4ff19cb6a1fe7dd3cb1478f042275e659e44a) + aggiornamenti vblank e aspect-fit: due target distinti `jet2_xenos_hardware_display_native` e `_expanded`, pattern sintetico di orientamento/colori, 360 present. I contatori fisici devono osservare i flip; il marker conferma il percorso di controllo, **non** i pixel TV. Compilazione hardware prevista come artefatto dopo i gate; non avviare questi XEX in Xenia.

## 4. Delta ancora da collaudare

- [Stock render state c6a9f91](https://github.com/ulustario/Jet2/commit/c6a9f911e2478feeff48fc51585f81b6e960aaf2): sampler anisotropico rispetta min/mag/mip linear come host desktop (AF stock non alzato), capability wireframe se esposta per stato originale, log esplicito di texture non supportate. Aggiunto `jet2_xenos_gpu_device_stencil`: D24S8, mask low nibble, compare EQ/NE, depthFailOp, 4096 pixel guard. **Solo sintassi host verificata, esecuzione PPC/Xenia pendente.**
- [Bounded reuse 7c575d3](https://github.com/ulustario/Jet2/commit/7c575d3698f9277bc5188f741c165298502a9008): max 128 pipeline LRU, 64 sampler LRU, descriptor set per pipeline riscritto ad ogni draw, due UBO scratch buffer cap al limite device effettivo. Stesso oracle Submit; verifica in due draw una creazione e un hit per pipeline/sampler e 256 byte uniform riusati. **Runtime ancora pendente**, nessuna dichiarazione di 60 fps. Cache runtime ≠ cache GitHub.
- Restano limitazioni V4X reali (es. mip chain 3D multiple, border color diverso da nero trasparente/bianco opaco; niente falso supporto o scarto silenzioso di livelli/precisione). Gli asset legittimi reali diranno quali percorsi sono effettivamente necessari.

## 5. Prossime verifiche

1. Il [candidato integrato](https://github.com/ulustario/Jet2/actions/runs/52866370265/artifacts/18289255683) è collegato. Avviarlo su console e verificare prima il display con il [pacchetto WSI](https://github.com/ulustario/Jet2/actions/runs/52866370265/artifacts/18289083156).
2. [Stencil](https://github.com/ulustario/Jet2/actions/runs/52816836487/job/163495920600) superato su Xenia nella campagna 33. Misurare il riuso delle risorse e i tempi sul dispositivo.
3. Provare anche le due varianti dei quadranti come indicato nella [procedura per la console](ENVIRONMENT.md#collaudo-su-xbox-360).
4. Appena il riuso è verificato, ridurre allocazioni e sincronizzazioni del percorso originale: scratch geometria dinamica limitato, batching per target/pass, uniform/vertex/index ring bounded, descriptor per draw in-flight, fence e lifetime. Copy/Read/Release/Present impongono confini reali. Misurare memoria/tempi su hardware prima di affermare parità 60 Hz. Niente migliorie grafiche prima della stabilità.
5. Verificare risorse legittime reali e shader hash-only mancanti tramite cattura locale privata. Poi intro/menu, gameplay, scene, effetti/shadow/stencil, texture/suono/control, loading e stabilità del frame. L'obiettivo resta esperienza e performance almeno pari all'Xbox originale.
6. Solo dopo un gioco stabile, si potrà valutare un profilo opzionale entro massimo 1080p; **nessuna di queste opzioni è parte del lavoro corrente**.

## 6. Come mantenere questo documento aggiornato

Per ogni nuovo gate riportare separatamente: commit preciso, run/job e artefatto, cosa è stato davvero eseguito, numero di errori/pixel, input sintetico o risorsa legittima locale, esito hardware o emulazione, limitazioni e prossimo passo. Un successo di compile/link non è automaticamente un successo runtime; un marker di present non è una misura dei pixel TV. Conservare versioni riproducibili e solo cache utili; niente log/asset privati nei release pubblici.
