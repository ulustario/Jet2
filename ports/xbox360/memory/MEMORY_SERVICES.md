# Servizi memoria Win32 per Xbox 360

Aggiungere `host/xbox360/memory_services.cpp` e
`host/xbox360/memory_query_native.cpp` insieme a `memory_abi.cpp`,
in luogo di `host/posix/memory.cpp`. Compilare con gli include di
`host/posix` e xsdk. L'adattatore kernel è una TU separata:
l'header xsdk e quello Win32 Jet2 hanno tipi omonimi ma layout differenti
su un host a 64 bit.

- VirtualQuery copia le sette parole restituite da NtQueryVirtualMemory.
  Controlla range e buffer; sulle pagine immagine, per STATUS_INVALID_PARAMETER,
  restituisce esclusivamente una pagina valida verificata via MmQueryAddressProtect
  e MmIsAddressValid, senza inventare allocation base/type.
- IsBadReadPtr verifica interi intervalli, esclude guard/noaccess/reserved/free
  e overflow a 32 bit. Come ogni controllo a priori non impedisce un altro
  thread di liberare o proteggere la memoria immediatamente dopo.
- GetSystemInfo ricava il numero di thread hardware da sysconf (6 su xsdk),
  4 KiB pagina, 64 KiB granularità. Non implica placement automatico dei pthread.
- KernelHeapAlloc/Free supportano solo heap processo e sentinel null, come
  richiesto da kernel.cpp; usano calloc/free nativi xsdk (16 byte allineati),
  con memoria zero anche per flags=0, coerente con Jet2 desktop. Come il PC,
  il puntatore in ingresso a Free deve essere stato allocato da tale heap;
  non si promette rilevamento puntatori invalidi/double free. HeapDestroy
  rifiuta: nessun heap privato è stato creato. Non esportano HostLowHeapAlloc,
  né sostituiscono global malloc/new, né abilitano --wrap. HostOwns continua a
  identificare solo l'arena virtuale. L'originale host/crt.cpp deve ancora
  essere adattato al confine di ownership del CRT e a WideBlockFreed;
  in particolare non va collegato ancora alla build target.

Host test (Linux): usare `-isystem host/posix` e un include dir che contenga
soltanto il symlink xsdk -> checkout/include/xsdk, non tutti gli header
xsdk/include (rimpiazzerebbero quelli Linux). Compilare con GCC C++17,
-Wall -Wextra -Werror -pedantic -pthread e UBSan oppure ASan:
`host/xbox360/memory_services.cpp host/xbox360/memory_query_native.cpp
ports/xbox360/memory/query_native_mock.cpp ports/xbox360/memory/memory_services_host_test.cpp`.
Mock delle tre API NT; PASS per entrambi i sanitizer (LeakSanitizer disattivato
nel sandbox perché ptrace). Test di concorrenza heap 4 thread,
regioni miste/limite 4GB, guard, image fallback, errori kernel e output size.

Probe target: compilare `ports/xbox360/memory/memory_services_probe.cpp`
insieme a `memory_abi.cpp`, ai due file sopra e include host/posix;
per integrarlo nella suite comune definire JET2_INTEGRATED_PROBE e chiamare
`run_memory_services_probe()`. Fornisce marker
`XENON_MEMSERV PASS: VirtualQuery, IsBadReadPtr, protection, process heap, system info`;
il probe standalone include callback WideBlockFreed vuota esclusivamente per
il test. Verifica runtime target ancora da eseguire (nessuna GHA lanciata).
