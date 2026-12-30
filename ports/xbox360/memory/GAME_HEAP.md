# confine CRT e heap XAPI della 360

Il port non può riusare host/crt.cpp che assume memoria alta a 64 bit, header
prima di ogni puntatore e wrapper globali. Il percorso `JET2_XBOX360_TARGET`
di `host/watch.cpp` collega ora HostHeapAlloc/HostHeapFree al nuovo
`host/xbox360/game_heap.cpp`. È il percorso XAPI esplicito, non sostituisce
`malloc`, `calloc`, `realloc`, `new`, `delete` o heap dei servizi kernel.
Native newlib continua a gestire le proprie allocazioni. Non abilitare --wrap
e non collegare il CRT desktop. Il resto di watch.cpp è invariato.

Il GameHeap usa allocazione nativa calloc (16 B aligned in xsdk) e metadata
separati, in hash table con lock pthread: dimensione esatta, zeroing anche
senza HEAP_ZERO_MEMORY, tail da 8 byte come il desktop. HostHeapFree rifiuta
puntatori estranei/interni e doppio free in corso senza leggere metadata
davanti a indirizzi arbitrari. Puntatori nativi devono essere restituiti al
CRT, non al GameHeap. La stessa callback WideBlockFreed del desktop viene
chiamata fuori dal lock; reentrance sul medesimo blocco fallisce, su un blocco
diverso funziona. La tabella non è un rilevatore di stale pointer nel caso
in cui l'allocatore riusi lo stesso indirizzo successivamente.
Nessuna sincronizzazione tra free e accessi del chiamante; resta il contratto
di lifetime del gioco. XAPI precedente ignorava l'argomento HANDLE e flags:
anche qui il wrapper preserva quella semantica, non implementa heap privati.
`HostHeapCheck` dà conteggi XAPI, corruzioni live e già liberate, non finge di
coprire tutto il CRT. Se lock occupato non attende, utile al crash logger.
`g_systemHeap` rimane il simbolo compatibile, non ha effetto sul CRT nativo.

Host test: GCC C++17 -Wall -Wextra -Werror -pedantic -pthread con
-fsanitize=undefined e address,undefined (LSan disabilitato causa ptrace).
Compilare game_heap.cpp + ports/xbox360/memory/game_heap_host_test.cpp.
PASS: 0..64 byte, zero/alignment, dimensione esatta, rifiuto foreign/interior,
free con callback annidata + reentrant reject, canary corrotto contato, 4096
allocazioni su 8 thread. Probe standalone host PASS e syntax watch.cpp
con macro target e senza PASS.

Target: game_heap.cpp + game_heap_probe.cpp, funzione run_game_heap_probe().
Marker XENON_GAMEHEAP PASS. Standalone definisce WideBlockFreed test-only.
Se integrato con JET2_INTEGRATED_PROBE, la callback di test unica della suite
deve invocare `game_heap_probe_on_free(void*,size_t)` oltre agli eventuali
check propri (la chiamata è no-op fuori dal GameHeap probe). Non collegare
questa callback di test in una build reale. In quella, usare WideFiles.cpp
come sorgente del callback. Xenia ancora da eseguire.

Residuo: il game logic che chiama direttamente malloc/free/new resta sul
CRT nativo e non attiva WideBlockFreed. Per dimostrare la corretta ownership
dei file wide è necessario mappare e adattare esplicitamente quei confini
o introdurre wrappers solo delle object file game, non globali/librerie,
dopo test di provenance. Non esportare HostLowHeapAlloc prima di questo
passo. Native CRT non equivale a piena compatibilità dell'heap desktop.
