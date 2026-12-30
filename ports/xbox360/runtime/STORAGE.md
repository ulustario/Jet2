# Bridge storage game → kernel reale, bootstrap offline

Il codice principale non usa una funzione fittizia CreateFileA:
`host/xapi_names.cpp` inoltra a `host/files.cpp`, che traduce il percorso e
chiama CreateFileW/KernelReadFile/KernelWriteFile implementati dal vero
`host/posix/kernel.cpp` (target macro); xsdk esegue open/read/pread/write/stat.

Target-only storage_route.hpp classifica D:/A: (dati disco), T:/U: (save),
Z: (cache), D:/$disc (originale, fallback cache solo se completo),
U:/$graffiti, e unità xsdk esplicite. Conserva case del nome e normalizza
separatore; non accetta .., unità DOS sconosciute, accesso raw device o
$custom/$net non implementati. DataFolder esistente usa JSRF_DATA se valido,
altrimenti game:/game/ se Media c'è, altrimenti game:/; SaveFolder usa
JSRF_SAVE oppure game:/save e CacheFolder usa game:/cache oppure save/cache.
I dati reali di gioco vanno forniti separatamente in locale, non inclusi.
La modalità bootstrap è offline: nessun mod lookup, custom music o net read
hook, non finge di supportarli. Gli originali percorsi PC (mod, rete,
lingua italiana) restano invariati. Integrazione italiana su target e
politica definitiva save su hdd:/ separata sono ancora da implementare,
specie in caso di esecuzione da DVD in sola lettura.

HostGetDiskFreeSpaceEx target interroga statvfs sul percorso tradotto invece
dei 2 GB fittizi del desktop. Fallimenti restituiti al chiamante, prodotti
64 bit con guard overflow. XGetDiskSectorSizeA mantiene 2048 byte (settore
logico del lettore originale), non rappresenta il cluster fisico FATX.
HostDiscFileWhole usa GetFileSizeEx + limite valido DWORD, ReadWholeOwned
VirtualAlloc e HostDiscFileFree VirtualFree; non mescola heap CRT.
Kernel SetFileAttributesW target supporta read-only/normal/archive tramite
stat/chmod, verifica errore, GetFileAttributesExW riflette il flag read-only.
XLaunchNewImageA target esce su NULL e restituisce NOT_SUPPORTED per altri
titoli, non lancia altri programmi. Save migration/cloud sync, mod, altri
titoli, log/UI e asset decoding non sono coperti da questo delta.

## Gate asset-free

Host test collega realmente host/files.cpp, host/xapi_names.cpp,
host/posix/kernel.cpp, sys_runtime.cpp, sys_paths.cpp, memory_services.cpp,
memory_query_native.cpp con -DJET2_XBOX360_TARGET=1 -DJET2_STORAGE_HOST_TEST=1
-D__stdcall= -D__cdecl= -std=c++20 -ffunction-sections -fdata-sections
-Wl,--gc-sections e include host/posix, host, xsdk (solo subdir xsdk per host).
Aggiungere storage_probe.cpp + storage_host_support.cpp (mock VM e
ExLoadedCommandLine) e query_native_mock.cpp. Test UBSan e ASan PASS
(LSan non disponibile nel sandbox). Desktop host/files syntax PASS con
warning preesistente XLaunchNewImageA (target diverso, warning eliminato).

Target: link host/files.cpp, host/xapi_names.cpp, host/posix/kernel.cpp,
host/xbox360/{sys_runtime,sys_paths,memory_abi,memory_services,memory_query_native}.cpp,
macro target e gc-sections. In bootstrap reale aggiungere host/watch.cpp,
game_heap.cpp e wide_ownership.cpp (vera callback WideBlockFreed;
HostMissionBuiltFreed e log/device dovranno ancora essere collegati dove usati).
Probe standalone storage_probe.cpp usa marker XENON_STORAGE PASS;
integrato usare JET2_INTEGRATED_PROBE e run_storage_probe(), memoria virtuale
reale, callback test già presente. Non collegare storage_host_support.cpp
sul target. Questa è una build diagnostica separata dal gioco: imposta
JSRF_DATA/JSRF_SAVE a fixture game:/jet2_storage_probe e inizializza cache
statiche delle cartelle; non eseguirla prima del vero bootstrap nella
medesima istanza. Crea esclusivamente una directory nuova (rifiuta esistente),
tre file sintetici 5 byte, verifica alias e read-only, save/cache e statvfs,
cerca di ripulire i propri file. Nessuna risorsa gioco, niente login/
download. Target non eseguito in questo ramo; nessuna GHA avviata.
