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
