# Jet2 / JSRF — port nativo Xbox 360: rapporto di avanzamento

**Aggiornato:** 30 dicembre 2026, 16:15 CET. Documento vivo, da aggiornare a ogni consolidamento distinto di codice o risultato verificato.

## Obiettivo e perimetro
Portare Jet Set Radio Future, tramite il progetto Jet2 e il riferimento Jet2Decomp, a un eseguibile **nativo PowerPC Xbox 360**, preservando l'esperienza originale (risoluzione logica 640×480, 4:3, cadenza originale). Il primo traguardo è un gioco completo e stabile, non una raccolta di test. Le eventuali opzioni migliorative saranno studiate ma non implementate prima della stabilità e di una decisione separata; nessuna risoluzione interna o di uscita oltre 1920×1080.
- [Fork di lavoro](https://github.com/ulustario/Jet2/tree/xbox360-port); [upstream](https://github.com/2Jet2Set/Jet2); [Jet2Decomp](https://github.com/2Jet2Set/Jet2Decomp) (submodule fissato a `c4180434eeacf7bfb69ad82a97c52793a5bdaa8d`).
- Il ramo principale resta invariato. Si usano runner standard GitHub Actions, non macchine a pagamento o workstation del proprietario. Nessun dato del gioco o ISO è incluso; i test usano fixture sintetiche e codice pubblico, e per i collaudi completi occorrerà una copia originale legittima locale.
- [Proposte di opzioni future, solo studio](https://github.com/ulustario/Jet2/blob/xbox360-option-design/ports/xbox360/OPTIONAL_IMPROVEMENTS.md).

## Stato attuale confermato

Nuova campagna [52778495201](https://github.com/ulustario/Jet2/actions/runs/52778495201) in corso dal commit [e8b35461](https://github.com/ulustario/Jet2/commit/e8b35461159595f632963a376e5b5e8cabffa2b4): fix loader/audio/display, guardie lifecycle e texture, boot del costruttore reale, stress CPU/dati/scene sintetiche da 160/384/672 draw, ADX file, codec S3, clock. La compilazione finale non è ancora confermata.
Ultima revisione integrata in verifica: [09af2ca](https://github.com/ulustario/Jet2/commit/09af2cabbe260450ded7249f19bbe4d4294fef3a), [run 52774398038](https://github.com/ulustario/Jet2/actions/runs/52774398038): build core e inventario renderer riusciti, test Xenia core riuscito, configurazione main hardware riuscita; compilazione del candidato completo ancora fallita sui blocchi descritti sotto. Ultima revisione con risultati confermati [6d6308c](https://github.com/ulustario/Jet2/commit/6d6308c32a9d62063a7f14e8077a17dc4fe625ad). Ultima campagna [52770368316](https://github.com/ulustario/Jet2/actions/runs/52770368316). La campagna è rossa per compilazioni parziali fallite; numerosi XEX compilati indipendenti sono stati eseguiti con esito positivo. Non confondere il successo di una singola fixture con un gioco completo.

| Area | Stato verificato | Lavoro residuo |
|---|---|---|
| Toolchain | Compilatore PowerPC xsdk, XEX big-endian a 32 bit compilati e avviati su Xenia; cache ripristinata in circa 5 s in una build precedente | mantenere toolchain fissata, riproducibile; collegamento finale |
| Core | 279 unità originali + 5 matematiche compilate sul target; test effettivo Xenia su funzioni di gioco, matematica, regioni, ABI e logica | archivi finali, simboli e avvio |
| Endian | Toolkit letture esplicite LE/BE, buffer troncati e disallineati; test PowerPC per percorsi, modelli, stage, mesh, mappe, missioni, icone, cache, garage | nuovi loader Enemy, Effect, Misc, Mark, Event e formati misti; prova con asset reali |
| Memoria / OS | Xenia: memoria, ownership, diagnostica, filesystem, lettura/scrittura, salvataggi, storage, ABI; prova integrata servizi nativi PASS | nuova vita dei file, I/O asincrono, alias ABI, regressione integrata |
| CPU / SIMD | conversioni native, matrici, geometria e skinning testati; hash CPU nativo PASS su Xenia | prova target per dinamica texture e clock, completare compatibilità e integrazione |
| Grafica | Vulkan4Xenon 1.0; pipeline, triangolo, BGRA/BC1/2/3, profondità e trasparenza, shader offline. Device Draw e composizione reali con confronto pixel su Xenia | pipeline/shader residui, stencil, GPU fisica/WSI; cache e riuso a memoria limitata |
| Audio e controller | 48 kHz, stereo/5.1, controller, RIFF; mixer reale già verificato in un run precedente, codec ADX e WXCI reali PASS su Xenia nell'ultimo run | errore C++ audio/input e Frame, inizializzazione reale CreateSoundSystem→StartADX, risorse reali |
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

## Errori aperti e prossima campagna
Nella run 52770368316, quattro step non concluse: Frame mixer, loader nativi, inventario renderer e archivio audio/input. Il [job builder](https://github.com/ulustario/Jet2/actions/runs/52770368316/job/163333829745) è fallito; il log completo non è risultato scaricabile in questa sessione. La prossima campagna produrrà log compatti separati per gli errori, riutilizzerà la toolchain e gli archivi già costruiti nello stesso job e tenterà il link hardware completo. Non si dichiara risolto un errore senza nuova prova. 
- Integrare i nuovi moduli e chiudere gli archivi su PowerPC.
- Collaudare nuove fixture endian, ownership/I/O asincrono, alias nativi, codec/frame audio, clock e hardware display; test Xenia senza grafica per logica, offscreen con confronto pixel per grafica.
- Collegare l'eseguibile completo e produrre artefatti riproducibili; predisporre smoke hardware e poi prova della copia originale su console reale.
- Verificare schermata titolo, navigazione, salvataggio, caricamenti, missioni, continuità audio, prestazioni e stabilità sui livelli.
- Rilasciare solo dopo il collaudo; mantenere sorgenti, log essenziali, binari stabili e cache selettiva (niente accumulo di temporanei).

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
