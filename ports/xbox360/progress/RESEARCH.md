# Ricerca continuativa — port nativo Jet2 / Xbox 360

Registro di evidenza tecnica (solo sorgenti e documentazione pubblici). La ricerca serve a risolvere ostacoli del progetto, non a sostituire i test. Le versioni dei progetti esterni possono cambiare: fissare commit e licenze prima di integrare qualsiasi componente. Le indicazioni da Reddit sono piste, non prova del funzionamento. Non importare giochi, musiche, dump, XDK proprietari, firmware, chiavi o altri asset di terzi.

## Passata 1 — 30 dicembre 2026: riscontri nuovi, priorità immediate

### P0. Toolchain: verificato che il pin attuale contiene la correzione PPC32 del 25 dicembre

La documentazione xsdk ha segnalato un difetto del precedente GCC: in modalità PPC32 alcune istruzioni con aggiornamento del condition register valutavano soltanto i 32 bit inferiori, anche per dati a 64 bit. Un valore come `0x100000000` può quindi apparire nullo. La correzione usa `cmpdi`. Nello stesso aggiornamento viene evitato il passaggio via stack in diversi accessi alle lane VMX; il costo della dipendenza store/load era stato misurato dal progetto in 48 cicli, ma il guadagno del nuovo compilatore non è ancora misurato su console. La verifica del difetto 64-bit è riuscita in Xenia con la correzione; non attribuirle un test hardware non dichiarato.

**Verifica puntuale effettuata** sul nostro pin xsdk `6fc921789543ca47eb869419dfef9fac35912999`: Makefile blob `bd89cb1f2c22bf22a2d984dcdb3863424eb5ceb8` contiene già le due prove come prerequisiti per `libxsdk.a`. I file dei test esistono. **Non ricostruire la toolchain soltanto per questa notizia** se la cache è associata al pin verificato e le prove sono realmente state eseguite.

- [PITFALLS al pin](https://github.com/xenosworks/xsdk/blob/6fc921789543ca47eb869419dfef9fac35912999/docs/PITFALLS.md#64-bit-values-tested-by-their-low-word)
- [Makefile al pin](https://github.com/xenosworks/xsdk/blob/6fc921789543ca47eb869419dfef9fac35912999/Makefile) (cercare `record_form_check` e `vector_lane_check`)
- [Probe record form](https://github.com/xenosworks/xsdk/blob/6fc921789543ca47eb869419dfef9fac35912999/tests/record_form_check.c) e [probe lane VMX](https://github.com/xenosworks/xsdk/blob/6fc921789543ca47eb869419dfef9fac35912999/tests/vector_lane_check.c)

**Azione**: mantenere toolchain e static libs cache keyed a pin + hash patch + versione; archiviare esito delle due prove, non solo il log della compilazione. Nel nostro XEX di smoke, verificare valori 64-bit letti da volatile con low-word zero e high-word !=0, segno bit63/bit31, bit pattern double `1.0`, conversione a DWORD, confronti unsigned. Se un test fallisce, distinguere generazione di istruzioni, libreria cache e limite Xenia prima di toccare i decoder.

### P0. Nuovo esempio MIT di D3D9 su xsdk, con pipeline automatica e asset originali

[Engine360](https://github.com/YoMosa2009/Engine360) è stato appena presentato il 30 dicembre su [Reddit r/x360ports](https://www.reddit.com/r/x360ports/comments/1yx39v6/engine360_a_small_c_engine_for_xbox_360_homebrew/). Verificata la repository pubblica MIT: API simile a D3D9 con backend Xenos diretto su xsdk, Windows, asset pipeline e shader offline, esempi sintetici. L'autore dichiara test su PC/Xenia, **non ancora hardware**.

- [ARCHITECTURE: confine API/backends](https://github.com/YoMosa2009/Engine360/blob/master/docs/ARCHITECTURE.md) indica il backend `platform/xbox360/d3d9.cpp` e registro shader compilati.
- [tools/xenia_smoke.ps1](https://github.com/YoMosa2009/Engine360/blob/master/tools/xenia_smoke.ps1): prova a frame limitati con log e capture PPM della scena e del compositing finale.
- [PLATFORMS](https://github.com/YoMosa2009/Engine360/blob/master/docs/PLATFORMS.md): vincoli riportati dal progetto, da non prendere come prestazioni universali.

**Azione**: confrontare le semantiche di texture/stati D3D, draw e screenshot con il nostro bridge, senza sostituire quanto già validato. Ripetere capture su una scena matematica nostra con frame fisso, confrontare hash/regioni selezionate fra PC e Xenia. Se si riusa codice MIT, conservare notice e verificare dipendenze/compatibilità. Non usare contenuti di alcun gioco commerciale.

### P1. Calibrazione carico: Cuphead360 usa esattamente il metodo che serve a Jet2

[Documentazione Cuphead360, sezione Play](https://github.com/dougieprishpreed/cuphead360/blob/main/docs/BUILDING.md#9-play): strumenti host valutano il costo dei livelli usando contatori, poi calibrano il modello con tempi della console; un simulatore riproduce la sequenza di richieste texture per studiare gli stall. Log distinti per frame e fase permettono confronto fra build. La stima non è una misura se manca un log fisico.

Sorgenti primari verificati:
- [level_costs.py](https://github.com/dougieprishpreed/cuphead360/blob/main/tools/level_costs.py)
- [texture_cache_sim.py](https://github.com/dougieprishpreed/cuphead360/blob/main/tools/texture_cache_sim.py)
- [perf_report.py](https://github.com/dougieprishpreed/cuphead360/blob/main/tools/perf_report.py)
- [compare_runs.py](https://github.com/dougieprishpreed/cuphead360/blob/main/tools/compare_runs.py)

**Proposta per il nostro fixture** (non copiare coefficienti di Cuphead): separare carico decoder da frame simulato. Registrare per frame/update: numero attori e aggiornamenti skeleton, coppie/test collisione, chiamate draw, triangoli/vertici, upload/texture residenti e bytes, file aperti e memoria live/peak, buffer/voce audio e underrun. Trace seed e frame number, durata p50/p95/p99 e massimo, totale per fase. Usare fixture scale 1..4 come punti di scala e dataset originale autorizzato solo localmente per eventuale confronto numerico (mai dati o immagini in CI pubblica). Sulla 360 fisica calibrare coefficienti e overhead con il medesimo input. Validare previsione con un carico non usato per fit. Xenia misura la correttezza, non il frame budget hardware. Buffers log in memoria e flush ai confini di caricamento o termine; il profiling molto verboso altera i tempi.

### P1. Altri port 3D source-based verificati dopo le piste Reddit

- [CTR360](https://github.com/dougieprishpreed/ctr360) (GPL-3.0): port nativo PS1 con xsdk/V4X, conversione locale del disco posseduto, separa simulazione originale 30 Hz e visualizzazione 60 Hz. Il suo [README, troubleshooting](https://github.com/dougieprishpreed/ctr360#troubleshooting) indica una opzione `self_test` per controlli grafici all'avvio su console. Da adottare: test immagine/texture senza asset e verifica versione/formato risorse lato loader; **non cambiare frequenza di JSRF** prima di una baseline stabile.
- [BT3 Xbox360](https://github.com/Lucas-Tito/bt3xbx) e [release](https://github.com/Lucas-Tito/bt3xbx/releases): port del codice decompilato PS2 a PPC, con renderer/input/audio e conversione locale. L'autore dichiara che non tutti stage/personaggi/modalità sono stati testati; release 1.2.0 AGPL-3.0 (versioni precedenti del port MIT). È un buon esempio metodologico, non una libreria da incorporare senza audit. Il [progetto PC upstream](https://github.com/z3xox/Tenkaichi3Decomp) documenta anche confronto stato a ogni frame tra architetture: per Jet2, usare replay sintetico con input fisso e hash canonico dello stato (esplicito LE, senza puntatori/padding/hash casuali) per trovare la prima divergenza, non solo screenshot finali.

### P1. Esperienza di un altro port: risorse esaurite, endian nascosto e diagnosi crash

[Sonic 3 A.I.R. Xbox360, README tecnico](https://github.com/MDashK/sonic3air-xbox360/blob/main/x360/README.md#big-endian-of-the-emulation-phase-4): progetto usa un diverso runtime e toolchain, quindi **nessuna indicazione di installare o acquisire XDK**. I casi documentati sono interessanti: narrow write in enum nativo causa configurazione corrotta su BE; hash e serializzazioni devono avere una rappresentazione canonica; le union che leggono float da slot64 richiedono layout esplicito. Un bug su hardware di esaurimento descrittori dopo molte musiche causava insieme perdita audio e impossibilità di salvare; Xenia non basta a coprire queste condizioni. Il [log crash](https://github.com/MDashK/sonic3air-xbox360/blob/main/x360/README.md#crash-diagnosis) usa IAR, LR, SP ed ELF simbolico; il test crash è confermabile solo fisicamente.

**Azione**: test ripetuto load/unload stage/audio/save (ad es. 100 cicli sintetici), misurare handle di file/dir, riferimenti, allocazioni e ritorno al baseline; controllare byte write in `int`/enum e union narrow. Conservare ELF con simboli e mappa per lo specifico XEX della release diagnostica (artefatto senza asset), quindi symbolizzare indirizzi guest con il toolchain. Conservare log precedente per crash riproducibili. Non usare sorgenti o runtime proprietari.

### P1. Limiti esperimentali GPU / Xenia e strategia di verifica

Le fonti xsdk e V4X indicano differenze fra emulatori e console reale: cache write-combined, allineamenti, assenza del display controller in Xenia e ritardi di shader/resolve nelle prove. [V4X SUPPORT](https://github.com/xenosworks/vulkan4xenon/blob/main/docs/SUPPORT.md#memory-and-buffers): budget heap esposto 256 MB (non misurazione di memoria libera), type0 fisica WC e type1 cached per trasferimento CPU. [xsdk guide](https://github.com/xenosworks/xsdk/blob/main/docs/GUIDE.md#memory-the-gpu-reads) descrive invalidate e allineamenti. Evitare allocazione di un intero 64 KiB per oggetti piccoli quando si può suballocare; rispettare allineamenti dei diversi oggetti e fence. [xsdk GETTING_STARTED](https://github.com/xenosworks/xsdk/blob/main/docs/GETTING_STARTED.md#7-reading-the-log) spiega marker, status e log guest; [xenia_scan.py](https://github.com/xenosworks/xsdk/blob/main/tools/xenia_scan.py) individua istruzioni che Xenia potrebbe saltare dal disassembly.

**Azione**: integrare inventory opcode nello smoke se non già presente (`powerpc-xsdk-elf-objdump -d <ELF> | python <xsdk>/tools/xenia_scan.py`); mantenere output per funzione. Un PASS in funzione contenente opcode ignorati richiede un controllo aggiuntivo. Offscreen usare flag `--readback_resolve=full` e `--async_shader_compilation=false` dove supportati dal fork pinned, conservare checksum pixel/log di guest e uscita pulita. Distinguere host emulatore, guest Xenia, 360 reale. Test prestazionali veri soltanto su console; `vkbench` del progetto V4X è un punto di controllo del driver, non una misura del gioco ([V4X README](https://github.com/xenosworks/vulkan4xenon)).

### P2. Fuzzing di parser bounded oltre alle fixture dense

[LLVM libFuzzer](https://llvm.org/docs/LibFuzzer.html) e [Google FuzzTest](https://github.com/google/fuzztest/blob/main/doc/domains-reference.md) descrivono corpus, mutation guidate da copertura e input strutturati. [OSS-Fuzz, ideal integration](https://google.github.io/oss-fuzz/advanced-topics/ideal-integration/) tratta riuso di corpus per regressioni. Proposta: una entry per formato, riuso generatori sintetici già nel repo, alterare un campo (offset, next, count, sentinel, allineamento, alias) conservando il resto valido per raggiungere strati interni. Eseguire host ASan/UBSan, limite memoria/tempo, seed deterministico, ridurre i casi falliti e conservare soltanto sinteticamente generati. Invarianti: nessuna modifica dell'input, fail-closed senza parziale publish, bounds, round-trip LE, valori byte raw preservati, ownership liberata. Replay dei casi minimizzati anche su PPC. Non introdurre dependency pesanti nel target console, fuzzing host separato dal gate XEX.

## Stato azioni e continuità

- Informati i filoni build/CPU/GPU/SIMD/audio delle evidenze applicabili; nessuna modifica codice o workflow in questa passata.
- Fonte da approfondire nella prossima passata: confrontare Engine360 D3D9 state e offscreen harness con il nostro; cost counters/calibrazione Cuphead360, schema per trace Jet2 e invarianti di runtime; eventuali nuovi riferimenti non ancora trattati (non ripollare questi stessi documenti senza motivo).
- Riferimenti già noti dalla ricerca precedente: EduDicaseGameplay X360 v44 MIT, jet2-vita, Jet2Classic, ModTool, Dusklight, ioQuake360; non contati come scoperte nuove.

## Passata 2 — 30 dicembre 2026: analisi dei sorgenti reali e proposta telemetria minima

### Calibrazione: lettura dei quattro script Cuphead360

Sorgenti consultati direttamente (blob SHA registrati per riproducibilità):

| Script | Blob SHA | Dato utile |
|---|---|---|
| [level_costs.py](https://github.com/dougieprishpreed/cuphead360/blob/main/tools/level_costs.py) | `7f519123c6fbf36744d22c2b9e418c5518ad22b4` | raccoglie finestre PC, filtra caricamenti e momenti fuori scena, misura costo PC/console della medesima fase su scene comuni, usa mediana dei rapporti |
| [perf_report.py](https://github.com/dougieprishpreed/cuphead360/blob/main/tools/perf_report.py) | `536ea5d7180c37bc2bef1f0c0b3fda860b36cabc` | legge i log scene/window, trova frame lenti e fase dominante; nota che la media dei percentili su finestre non è il percentile dell'intera sessione |
| [compare_runs.py](https://github.com/dougieprishpreed/cuphead360/blob/main/tools/compare_runs.py) | `82d8f7c4b401375fe50961957b27cbb22773d641` | confronta visita alla stessa scena, hitches su 1000 frame, picchi player/texture/heap, underrun |
| [texture_cache_sim.py](https://github.com/dougieprishpreed/cuphead360/blob/main/tools/texture_cache_sim.py) | `4a014324c9ab879d5ac5fe87db84f84b64a272c3` | modello di residencies LRU e caricamento prioritario sulla sequenza di richieste; dimensioni e bandwidth parametriche |

Loro distinguono finestre host da 600 frame e console da circa 300, escludono finestre che attraversano un cambio scena/caricamento. Calibrano le fasi separatamente perché un rapporto CPU generico non descrive collisioni, script, draw e letture disco. Il loro fallback numerico non calibrato, le soglie e il modello di fixed step dipendono da Cuphead: **non trasferire i coefficienti a Jet2**. La cache simulator esclude alcune cause reali (ad es. sincronizzazione e GPU dinamica) se non presenti nel trace; non trattare le sue previsioni come misura.

### Jet2: riusare i contatori che esistono

Verifica dell'overlay corrente `host/device.cpp` (blob `d35addcf846e5118c8bd661091b0357130f65cc0` al momento della lettura): sono già presenti `s_stats` (draw, vertici, indici, cache geometry, cull), `g_spent[]` e `g_spentCount[]` per shader/texture, contatori per-frame `s_frameStats`, clock nativo QueryPerformanceCounter, riepilogo ogni ~2 s (FPS, lavoro medio/max, GPU, geometria), log hitch e `HostLogWhere`/`HostFrameRecord` anche sul percorso target. `s_slow=0` disabilita la costosa profilazione per draw desktop sul target; non riattivare contatori x86 o nuovi timer in ogni draw.

Minimo intervento suggerito, dopo conferma del link del gioco:

1. Nello stesso punto di Present in cui calcola già `now-lastFrame` e `took`, accumulare due istogrammi (intervallo completo frame e lavoro CPU, separati dal tempo GPU). Una tabella a contatori interi da 1 ms fino a 100/250 ms più overflow e max esatto richiede pochi KiB statici. Un solo campione per frame, nessuna nuova query per draw, niente alloc dinamica.
2. Stampare **un solo record di finestra da 120/300 frame** o al cambio flow/chapter/mission usando le informazioni di `HostLogWhere`. Esempio formato nostro, non implementato: `JET2_PERF v1 frame0=... frame1=... scene=... mode=... dt_p50_us=... dt_p95_us=... work_p95_us=... gpu_mean_us=... draws=... verts=... indices=... tex_upload_n=... tex_upload_bytes=... heap_peak=... fd_peak=... underruns=...`.
3. Contare in memoria le fasi non coperte (collision query/cast, skeleton, read/decode) al confine del modulo soltanto, snapshot una volta per finestra da statistiche già esposte dagli agenti CPU/GPU/audio, con flag diagnostico per l'eventuale dettaglio. Distinguere fasi simultanee: non sommare tempi CPU e GPU in parallelo come latenza seriale.
4. Per il primo carico sintetico usare i marker del gate `jet2_360_asset_fixture` (scales 1/4) oltre a frame/scene. Per correlazione PC/console, assegnare ID scenario, seed, build SHA e numero frame, es. `dense_model`, non nomi asset personali. Nessun contenuto originale nei log/artefatti pubblici.
5. Confronto PC/console per stessa workload e scena. Stimare on-host solo dopo almeno una misura fisica e verificarla con un altro scenario. Misurare regressioni relative, non FPS hardware da Xenia. Se si conserva solo un percentile per finestra, non mediare per ottenere il percentile globale: aggregare istogrammi o riportare distribuzione delle finestre. Misurare l'overhead con logging minimo vs logging completo. Il vecchio `host/log.cpp` documenta un flight recorder (frame + eventi memoria/file) che non va duplicato; controllare la specifica implementazione del provider target prima di estenderlo.

### CTR360: sorgenti reali boot, conversione, test, logging

| Sorgente | Blob SHA | Riscontro |
|---|---|---|
| [platform/xsdk/main_xsdk.c](https://github.com/dougieprishpreed/ctr360/blob/main/platform/xsdk/main_xsdk.c) | `a7c2c2d6f662b66c6ebbe2f41ed12d9c1bbf0dd2` | marker prima della risoluzione asset, verifica, save root, piattaforma, scratchpad, pointer repair, ingresso logica; fallimento chiude e ritorna errore |
| [platform/native_assets.c](https://github.com/dougieprishpreed/ctr360/blob/main/platform/native_assets.c) | `e0e9aa385be3f354ea3fd3b71980c6b244595f14` | risorse di base obbligatorie, media opzionali separate; manifest audio con count bounded prima delle moltiplicazioni, non nasconde override illeggibile |
| [platform/native_disc_image.c](https://github.com/dougieprishpreed/ctr360/blob/main/platform/native_disc_image.c) | `0592ddbb27771888b65b29de20eefa4307152b95` | traccia open e root disc separatamente, conserva errno prima di altri I/O |
| [tools/ctr360/cook_disc.py](https://github.com/dougieprishpreed/ctr360/blob/main/tools/ctr360/cook_disc.py) | `436a344bc5dab3fa20794b35ab3eaff44272b621` | usa la mappa di relocation del formato come fonte delle parole puntatore, trasforma campi scalari per schema e controlla che la trasformazione inversa restituisca i byte originali |
| [tools/xsdk/test_disc_cook.py](https://github.com/dougieprishpreed/ctr360/blob/main/tools/xsdk/test_disc_cook.py) | `4380e1d0b53cc4ee805ec5a17867912b6d579b84` | esercita lo stesso converter C con immagini/settori sintetici, CRC e input errati; output non creato in caso di fallimento |
| [tools/xsdk/build.sh](https://github.com/dougieprishpreed/ctr360/blob/main/tools/xsdk/build.sh) | `3c5154018153eda68ff13fc55866a73fe7639ee0` | audit fonti endian e gate dei moduli grafici, IO, log, shader prima del link; ELF e mappa per diagnosi |
| [tools/xsdk/test_log_buffer.py](https://github.com/dougieprishpreed/ctr360/blob/main/tools/xsdk/test_log_buffer.py) | `1436179a5fcec2b6a91cba6fda2c32821ee0be43` | prova in host il logger reale con batch di routine, flush warning/errore/boot, quattro writer concurrenti, watchdog senza frame che preserva le ultime righe |
| [platform/native_perf.c](https://github.com/dougieprishpreed/ctr360/blob/main/platform/native_perf.c) | `7851b1017e9378a596e793c800c7ec615ba132da` | modalità profiling con CSV e tempi per bucket, riepilogo e frame peggiori |

**Applicazione**: usare un preflight locale `check-only` degli asset posseduti con conteggi e dimensioni, non un converter in-place. Per file sintetici separare risorsa obbligatoria da opzionale esplicitamente; servirebbe un inventario di sostituti reali senza inventare parti mancanti. Per formati JSRF con copy-native esistente non cambiare strategia: aggiungere una prova di round-trip degli scalari quando il formato lo consente, distinguendo relocation (offset→puntatore non reversibile senza metadata) da endian conversion (reversibile). Loggare il marker prima della fase e dopo; un errore include code/bytes/offset, non dati del gioco. Non implementare adesso nuove feature grafiche/interpolazione.

### Conferma warning descrittori sul pin effettivo

[File slot xsdk al pin](https://github.com/xenosworks/xsdk/blob/6fc921789543ca47eb869419dfef9fac35912999/src/file.c), blob `93a6c0b5ede941521c822d2e3a2f71e71c6ee7d1`: 32 slot di file condivisi anche con directory, console descriptor 0–2, inizio socket verificato da static assertion, claim/release atomici. Non è lo stesso difetto di non-thread-safety di Sonic3AIR, ma la stessa risorsa limitata. [Dir streams al pin](https://github.com/xenosworks/xsdk/blob/6fc921789543ca47eb869419dfef9fac35912999/src/dir.c), blob `f8216030aba19a605f7290f4d3ed9f27b7a8312b95`, conferma che aprire directory consuma descriptor. Esiste già il contatore `xsdk_file_flushes()`, utile per quantificare costo dei flush senza strumentare ogni riga. Prima misurare e correggere leak/reload; se occorre aumentare il pool, modificare insieme il confine socket e verificare invarianti del runtime (non cambiare solo una costante). Test stress 100+ cicli, foto dei descriptor live e peak ogni finestra, letture/audio/save simultanei, close-before-rename; confrontare con [caso reale Sonic3AIR](https://github.com/MDashK/sonic3air-xbox360/blob/main/x360/README.md#lost-music-and-saves-during-play-1910). Comunicati a CPU/root.

### Prossimi approfondimenti non ripetitivi

- Engine360 direct D3D9: audit delle semantiche di render target, texture delivery e capture rispetto alla bridge attuale; nessun code import automatico.
- Ricercare come testare sinteticamente i casi di texture residenti e uso memoria (contabilità/stress LRU, non benchmark con asset commerciali), partendo dai limiti già verificati.
- Studio mirato di asset conversion/check-only e smoke perate (p.es. ulteriori progetti source-based di fine 2026), evitare ripetere queste fonti senza cambiamento o nuova domanda.
