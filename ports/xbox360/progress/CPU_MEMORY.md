# Stato port Xbox 360: memoria, runtime, storage e ABI CPU

Checkpoint 30 dicembre 2026. Profilo nativo PPC32 big-endian, gioco originale come riferimento; zero asset commerciali nel repository. Questa nota distingue prove sintetiche host da esecuzione reale PPC/Xenia: non equivale a un avvio completo JSRF.

| Componente | Commit di sviluppo | Evidenza |
|---|---|---|
| PageRuns32: reserve/commit/decommit/release e compatibilità xsdk | `0a5dc4e99070d0e8ba9759c679185e5b6342515b` | target Xenia PASS |
| VirtualAlloc/Free/Protect, vera memoria NT | `883c110c4f798b018a849121f969df6aa6f7eb0a` | target Xenia PASS |
| Lock, condition, tempo monotono, lifecycle pthread | `6efe29b63cbf1bce4bcb7fe9e28bfcbff4cfb952` | target Xenia PASS |
| VirtualQuery, IsBadReadPtr, GetSystemInfo, heap CRT nativo | `c8d35e7f131ff1c1d2264ecf9e4b779db2b1faf3` | target Xenia PASS; memoria reale e confine ABI |
| File Win32 nativi, posizioni/offset, lettura e scrittura | `9772c0e64f1d74de08936f41616758bc4d1c0ff5` | target Xenia PASS, run 52765333356 job 163317604102, dopo correzione QueryThreadCycleTime |
| Heap gioco: allocazioni allineate 16 byte, zero-init, metadata e canary | `aaa9a2b4ffabe9f2e2bd3f937a599b8b83e634d4` | target GameHeap PASS; nessuna sostituzione globale cieca di malloc/new |
| Correzione timeout monotono anticipato del backend pthread | `38c3006afd0f85f3989aa139bf8f794de31cc131` | regressione run 52763032693 job 163309071609; dopo correzione 5 sessioni target Xenia PASS, deadline non allentata |
| WideOwn/WideOwnSized, rilascio annidato, ABI SIZE_T e QueryThreadCycleTime | `2be906c473362b129a85bbd86819023ab2de7bb5` | target ownership/Stage/FS PASS; QueryThreadCycleTime restituisce FALSE/ERROR_NOT_SUPPORTED, nessuna misura CPU inventata |
| Storage offline drive D/A, U/T, Z e percorsi xsdk | `3529977d967d95f2b3850407c829141406151e21` | target Xenia XENON_STORAGE PASS |
| Salvataggi locali e hash Jet2 esplicito little-endian | `d9052e8159e28ae38b98f2f0ec1f310554e45fd8` | target XENON_SAVE PASS; nessuna pretesa di verificare la chiave console Xbox originale |
| Codifica file save canonica LE: payload 0x3508, slot 0x3560, file 0xA06C, temp/flush/rename | `5105c260536d4a989d42683891f283fdf2dbbbd3` | target XENON_SAVECODEC e XENON_SAVEFILE PASS |
| Diagnostica reale xsdk, recorder limitato, unwind thread corrente | `eb00d6013f941ab22a453598346b0482fc3f4a40` | target XENON_DIAG PASS |
| Archivio servizi nativi unico per core, audio, renderer | `af183fdea5bc5963cc09de3eff178395a4414f60` | host + target XENON_NATIVE_SERVICES PASS |
| ABI LARGE_INTEGER/ULARGE_INTEGER HighPart/LowPart PPC32 BE, vera HostLogLine | `9bd779a169b96e1c311b1ccac3b963900d9bd2b2` | target XENON_INTABI PASS |
| File lease su I/O concorrente, handle duplicati | `033459a42e9f34e7bde30237cee33fdfcb55e2f3` | host UBSan 30 corse CloseHandle/read deterministiche; suite unificata PASS. Gate target della nuova correzione in verifica |
| AsyncFile/CMFile2 Offset64, memcpy offset packed, limiti EOF; callback ReadFileEx e pausa cooperativa CAlertableThread | `b3d9ab15b58faf96a41bc5776efb1a4d5c2d605b`, `6da88597d6688720da07facda73964e0319a6550` | host UBSan 5 sessioni XENON_ASYNC PASS, desktop syntax PASS, staging e offsetof LE/BE simulato PASS; target Xenia PASS artifact 18249814211, exit guest 0 |
| TalkEventFiles: 5/6 lingue, fallback, TalkCam record bounded e WideOwn | `4c5079be5cf6ac0068db7bbcf422dd967c2e33e0` | host ASan/UBSan XENON_TALK_DIALOGUE PASS, TU reale host compila; target/asset non ancora provati |

| FileManager: dimensione logica esatta, reject short read, cache senza alterare InternalHigh | `23fda3e07be7e732767368c5141cb5d34c42ff3f` | host XENON_FILE_LOGICAL PASS, suite servizi 11 marker PASS; TU FileTypeReaders compila con dichiarazioni ABI temporanee; gate target pendente |

| Lifecycle bootstrap (risorse, root, RT failure sentinel) | `9f8bbe41f726fc9b8bee01800637b8f2b2c94e0d` | host staging stretto e compilazione Musashi/ActMan/Jet2 PASS; vero distruttore PPC in verifica |
| Thread reap, FD accounting, per-file cursor serialization, baseline finale | `8829c0137260b472c066ca519050e5cf79161a55` | host XENON_THREAD_REAP / XENON_FILE_DESCRIPTORS PASS; prior 30 close/read races + suite unificata PASS; target cap e teardown in verifica |

Gate successivo confermato direttamente: artifact **18249814211** contiene XENON_ASYNC PASS, XENON_FS PASS, tutti i servizi e `exit: status 0`, con titolo terminato in Xenia. Non include probe FileLogical, stress CPU, reap/descriptor di nuova introduzione.

Ultimo gate integrato confermato dal coordinatore: run **52770368316**, artifact **18250185978**, uscita guest 0 con XENON_INTABI, XENON_NATIVE_OWNERSHIP, XENON_DIAG, XENON_FS, XENON_SAVECODEC, XENON_SAVEFILE, XENON_STORAGE e XENON_NATIVE_SERVICES. WXCI reale PASS nello stesso ciclo. Il gate non certifica ancora le modifiche successive né il gioco completo.

## Confini attuali

- `ports/xbox360/game_build/native_services.cmake`: archivio `jet2_360_native_services` usa 14 TU reali, separato dagli header legacy e dai componenti desktop esclusi.
- La memoria di gioco viene allocata attraverso i provider compatibili; CRT globale conserva il relativo ownership. I puntatori 32 bit non possono passare indiscriminatamente a una funzione x64/wide. I record LE su disco devono essere convertiti al confine, non facendo swap dell'intero file.
- Il thread può sospendersi da sé o cooperare nel wait alertable. La sospensione esterna arbitraria non è supportata e restituisce errore. ReadFileEx fa I/O sincrona effettiva e consegna callback nel successivo wait alertable; non promette cancellazione asincrona. I duplicati condividono un lock per File durante le syscall, non il lock globale; l'atomicità di una sequenza applicativa seek+read separata resta responsabilità del chiamante. Il pin xsdk contiene `FILE_SLOTS=32`; non aumentato, limite reale condiviso con CRT. Vedi `THREAD_FILE_LIFETIME.md`.
- Il port salva sul filesystem nativo locale con firma Jet2 coerente. Non simula memory unit Xbox originale, chiavi console e servizi online.
- Video guest virtuale compatibile NTSC/60, 640×480 4:3 (come impostato dal renderer); uscita fisica separata dal backend grafico. Non riportare i flag guest come misura reale del display fisico.
- TalkEvent: il riconoscimento TE/PTE è derivato dal percorso reale del port PC; serve verifica sul dump autorizzato dell'utente, non basta la fixture sintetica.

## Prossimi passi

1. XENON_ASYNC già verificato PPC/Xenia. Integrare e verificare XENON_TALK_DIALOGUE, XENON_CPU_STRESS, XENON_THREAD_REAP e XENON_FILE_DESCRIPTORS; gate lifecycle reale dopo link main.
2. Integrare e validare su target la nuova lettura logica del FileManager originale (XENON_FILE_LOGICAL), verificando il comportamento sui file reali e i percorsi cache. Non modificare genericamente RelocateSection nei loader che usano copie native dei payload LE.
3. Chiudere linker del main reale e delle librerie audio/grafiche; usare diagnosi native, senza stub di successo.
4. Avviare il titolo con fixture autorizzata; verificare bootstrap, caricamento, salvataggi, durata sessioni thread e corretto ownership su console reale. Prestazioni e margine RAM vanno misurati dopo correttezza, non assunti dai soli probe.

Questo report è un checkpoint tecnico, non una release del gioco.
