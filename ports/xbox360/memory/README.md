# Memoria Xbox 360: primo componente

Base Jet2: `6a4d39171a8700e4409e9aa548eeb9455a6cb05e`. Componenti indipendenti in `host/xbox360`, **non ancora collegati a host/crt.cpp o build.py**.

## Audit

* `host/posix/memory.cpp` traccia pagine da 64 KiB in uno spazio di 48 bit, con un limite `(size_t)1 << 40` non valido sul target PPC32. `PageRuns32` mantiene la semantica dei run (intervalli adiacenti distinti, HostOwns anche per puntatori interni e RunBytes solo su basi esatte), ma copre 32 bit con 16 KiB di bitmap.
* `host/posix/sys_posix.cpp::Clear` usa MAP_FIXED: xsdk non lo supporta. Non implementare MEM_DECOMMIT/commit come no-op; per riprodurre le API Windows serve un percorso che distingua riserva, commit, decommit e release, e gestisca correttamente la semantica di WideBlockFreed.
* `host/crt.cpp` assume blocchi azzerati, allineamento 16 byte, header diagnostico, `WideBlockFreed`, e chiamate a `__real_malloc` per dati host. xsdk/newlib fornisce già malloc/new allineati a 16 byte, usa memoria virtuale per i buffer CPU e ha un heap cresciuto dinamicamente. NON usare --wrap globale alla cieca: nel target le librerie statiche newlib/SDL possono usare malloc e free.
* L'allocatore arena PC usa un Block di due size_t, quindi Header=16 mentre su PowerPC 32 bit diventa 8. Il payload del relativo HeapTake non resta automaticamente allineato a 16. Evitare di trasportare lo stesso layout senza verificarlo.
* Le texture e i buffer GPU necessitano invece delle API GPU di xsdk (es. xsdk_gpu_alloc). Non condividere il percorso CPU con le allocazioni fisiche della GPU.
* Fonti SDK già presenti nel checkout: xsdk `6fc921789543ca47eb869419dfef9fac35912999`, docs/GUIDE.md, sezioni Memory e Anonymous pages and generated code; src/mman.c. mmap supporta MAP_PRIVATE|MAP_ANONYMOUS, munmap può decommittare subrange e rilascia la riserva all'ultima pagina. mprotect solo su pagine committate.

## Contratti

`PageRuns32`: round up controllato; verifica non-overlap prima di registrare, range esclusivo superiore con validazione, nessun accesso oltre bitmap, distingue run adiacenti, rifiuta il rilascio da un puntatore interno. Tabella zero inizializzata.
`PageArena32`: associa il tracker al provider, rilascia run validi e conserva ownership se il provider non conferma release. L'esterno serializza tutte le operazioni, incluse query, con un lock; il tracker non legge la memoria del gioco. Il provider deve restituire indirizzi non sovrapposti, reali, nuovi, 64-KiB-aligned, oppure zero; un provider che viola il contratto non è recuperabile in modo sicuro rilasciando una mappatura potenzialmente sovrapposta.
`XsdkPageProvider`: usa mmap anonimo, allinea a 64 KiB, elimina prefisso/suffisso via munmap parziale, controlla range di indirizzi; non prende possesso di MAP_FAILED. Non è stato ancora provato con il target. Il wrapper futuro di VirtualFree deve notificare WideBlockFreed secondo ciascun tipo di operazione, prima dell'unmapping. Non è già implementato qui.

## Verifiche

```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=undefined ports/xbox360/memory/page_runs_test.cpp -o /tmp/page_runs
/tmp/page_runs
```
Ripetuto anche con ASan senza leak checker. Entrambi PASS. Coperti: size 0 e overflow, allineamento, overlap atomico, appartenenza interna, confini 0xFFFFFFFF, run adiacenti e massimo spazio rappresentabile, rifiuto di indirizzi non-base/doppio free, fallimento release provider e allocazione.
L'adapter xsdk_pages.hpp ha passato compilazione di sola sintassi sull'host Linux, non esecuzione su console.
Il target separato `jet2_360_memory_probe` è preparato per validazione PowerPC, Xenia e hardware. Non ancora compilato/eseguito. Usa due mapping reali, legge zero, scrive/legge byte anche al confine, controlla ownership, release e nuova allocazione; marker log `XENON_MEM PASS` + exit 0.
