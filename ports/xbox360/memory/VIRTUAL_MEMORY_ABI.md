# Aggancio del layer virtuale Jet2 a Xbox 360

Base: commit integrato db084a525491a915ec1ac17de8771176e5646cc0 (precedente probe mmap validato in Xenia).
Questo lavoro NON cambia host/posix/memory.cpp né la build PC; il target futuro deve scegliere host/xbox360/memory_abi.cpp al suo posto.

## API effettive

- host/watch.cpp chiama HostLowAlloc per HostVirtualAlloc, host/xapi_names.cpp esporta VirtualAlloc per il gioco.
  KernelVirtualAlloc espone lo stesso comportamento per chiamate del codice host, KernelVirtualFree libera via provider nativo.
  L'ABI usa davvero questi nomi, non un wrapper solo nel test.
- HostOwns verifica l'appartenenza a una riserva virtuale anche per un indirizzo interno; HostVirtualRunBytes restituisce
  la dimensione arrotondata solo alla sua base; HostVirtualReadable distingue pagina riservata, committata accessibile e NOACCESS.
  Non è un sostituto generale di IsBadReadPtr: le allocazioni straniere/heap non sono tracciate qui.
- VirtualProtect restituisce protezione precedente della prima pagina e cambia un range completo solo se già committato.
- MEM_RESERVE a base nulla crea run separato da 64 KiB; MEM_COMMIT committa le sole pagine da 4 KiB
  richieste; reserve+commit o commit a base nulla effettuano entrambe in sequenza. Non si azzera una commit identica già valida.
- MEM_DECOMMIT mantiene la riserva e permette recommit (zero-fill del kernel), MEM_RELEASE richiede base esatta e size=0.
  Usa NtAllocateVirtualMemory/NtFreeVirtualMemory/NtProtectVirtualMemory raw: nessuna riserva di questo layer passa a mmap/munmap.
- WideBlockFreed viene invocato prima di MEM_RELEASE, come host PC, con lock rilasciato per supportare il percorso
  WideBlockFreed -> operator delete -> free. Una bitmap marca il run in fase di rilascio, così altri thread non possono mutarlo.
  Se release fallisce il tracker resta proprietario e consente retry; il callback potrebbe essere ripetuto e deve restare idempotente.
  Non invoca WideBlockFreed su decommit, coerentemente con il percorso PC esistente.

## Limiti da mantenere espliciti

- Non è ancora integrato in build.py/host/posix/kernel.cpp; non sostituisce HostLowHeapAlloc, malloc/new, KernelHeapAlloc,
  VirtualQuery, IsBadReadPtr o GetSystemInfo. Non usare HostOwns come ownership dell'intero CRT finché non sarà integrato il heap.
- Nessun MEM_RESERVE ad indirizzo imposto (non necessario nei call-site verificati), MEM_COMMIT misto
  (pagine committate + non committate) viene esplicitamente rifiutato, non trasformato in successo.
  Commit già effettuata con protezione diversa richiede VirtualProtect. Solo PAGE_READWRITE, PAGE_READONLY, PAGE_NOACCESS;
  niente esecuzione, cache flag o memoria GPU. Gli indirizzi la cui fine esclusiva eccede UINT32_MAX sono rifiutati.
- Provider raw deve restituire riserve disgiunte, base allineata 64 KiB e size esatto; rifiuta output diversi.
  Se la commit iniziale fallisce e fallisce anche la release di pulizia, la riserva viene messa in quarantena.
- Un mutex pthread serializza tutte le operazioni del tracker. La memoria applicativa resta responsabilità dei chiamanti;
  le query non garantiscono la validità futura senza una propria sincronizzazione. La futura integrazione thread deve
  proteggere da sospensione asincrona di un thread che detiene il lock, come KernelCritical nel port PC.
- Tutte le protezioni sono davvero richieste al kernel; niente no-op. Xenia può non replicare tutti gli effetti di protezione
  della console fisica; il test non cerca intenzionalmente fault. Hardware resta necessario.

## Test host

Linux x86_64: compilato **lo stesso memory_abi.cpp** con le dichiarazioni kernel xsdk originali e mock delle tre chiamate Nt*
che usano mapping reali MAP_32BIT sotto 4GB (opzione esclusivamente usata dal test host). L'header xsdk va esposto senza
ombreggiare gli header pthread e sys/mman nativi di Linux:

```sh
mkdir -p /tmp/jet2-xsdk-includes
ln -s /path/to/xsdk/include/xsdk /tmp/jet2-xsdk-includes/xsdk
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=undefined -pthread \
  -isystem /tmp/jet2-xsdk-includes host/xbox360/memory_abi.cpp \
  ports/xbox360/memory/memory_abi_host_test.cpp -o /tmp/vm_test
/tmp/vm_test
```
Ripetuto con ASan senza leak checker. PASS entrambi: reserve/commit/decommit/recommit zero,
protection/old, intervalli invalidi, release rientrante, callback annidato, rollback/error injection, 4 thread x32 allocazioni.

## Gate successivo

Target CMake jet2_360_vm_probe, oppure integrare run_virtual_memory_probe() al probe comune.
Nel test indipendente definire JET2_VIRTUAL_MEMORY_TEST_STUB (stub del callback WideBlockFreed), e nel probe comune
anche JET2_INTEGRATED_PROBE (niente main doppio). Aspettare marker XENON_VM PASS e uscita 0.
Il sorgente è pronto per il test PowerPC, non ancora compilato/eseguito su Xenia o console in questo ramo.
