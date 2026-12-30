# Link archive reale dei servizi Xbox 360

`ports/xbox360/game_build/native_services.cmake` offre
`jet2_add_native_services(jet2_360_native_services REPO "${JET2_REPO}")`.
Libreria statica 14 TU reali (kernel, sys_runtime/sys_paths, virtual/native
memory, game heap, WideOwn, native diagnostics, save_file_io, files,
xapi_names, threads, watch). Include host/posix e host *privati*: non
inquinano le TU legacy XTL. Macro target + calling convention vuote su PPC32;
C++20 e sezioni individuali. Linkare nell'end group del bootstrap (assieme
alle librerie gioco/render/audio); usare --gc-sections. Non linkare con la
vecchia implementazione host/posix/memory.cpp, host/crt.cpp,
sys_posix.cpp, host/log.cpp o host/specs.cpp. L'archivio non fornisce
finti servizi GPU, pad, codec, mod, networking, crash async, ecc.
Alcuni simboli Host* non fondamentali ancora dipendono dai sottosistemi reali
del gioco: il link completo li deve evidenziare, senza stub.

## Probe standalone target (xsdk)

Configura questa cartella CMake usando toolchain xsdk, build
jet2_360_native_services_test. Non usa support.cpp dei vecchi test (niente
finto WideBlockFreed o HostFatal). Gate unico collega l'archivio reale e:
- VirtualAlloc attraverso XAPI→HostVirtualAlloc→kernel native; WideOwnSized
  nested su buffer virtuale con callback reale, count diagnostica prima/dopo.
- GlobalAlloc GPTR attraverso XAPI→GameHeap; WideOwn figlio e free callback
  reale, CRT foreign pointer rifiutato, prova IsBadReadPtr su rodata/stack/
  heap CRT (richieste renderer static declarations e DrawUP). Log
  native readable ranges image/stack/CRT. Marker XENON_NATIVE_OWNERSHIP PASS.
- Diagnostica reale e unwind, filesystem Win32 reale, codec e I/O save
  canonico, signature/file replacement, storage, tutte fixture sintetiche.
- Marker conclusivo XENON_NATIVE_SERVICES PASS; status nonzero se fallisce
  qualsiasi gate. Nessun dato del gioco caricato. Storage probe è
  diagnostico e inizializza cache delle cartelle a fixture nuova.

## Host ABI audit (non PPC)

`JET2_NATIVE_SERVICES_HOST_AUDIT=ON` e `JET2_XSDK_HEADERS` a include folder
con soltanto xsdk/kernel.h etc (non header POSIX del target). Support.cpp
solo host emula le chiamate kernel NT con *mmap Linux reale MAP_32BIT*
e xsdk log output; non definisce WideBlockFreed/HostMissionBuiltFreed,
HostFatal, storage, kernel wrapper, game heap o altri servizi del gioco.
È lo stesso archivio. Target-shaped host diagnostics mode evita di
riportare offset XEX fittizi su LP64; readability stack/rodata/native CRT
si verifica solo su PPC perché host ha indirizzi fuori 32 bit.

Ambiente host disponibile senza CMake: eseguito equivalente
g++ -std=c++20 -DJET2_XBOX360_TARGET=1 -DJET2_DIAGNOSTICS_HOST_TEST=1
-D__stdcall= -D__cdecl= -D__fastcall= -Ihost/posix -Ihost -isystem include
-pthread -ffunction-sections -fdata-sections -fno-strict-aliasing
-fsanitize=undefined (o address,undefined), compilazione 14 TU elencate
nel helper + ar rcs archivio; link probe, support e diagnostics/filesystem/
save_codec/storage_probe.cpp con macro JET2_INTEGRATED_PROBE,
JET2_NATIVE_SERVICES_HOST_AUDIT, JET2_FS_HOST_TEST, JET2_STORAGE_HOST_TEST
e -Wl,--gc-sections. Entrambe UBSan/ASan PASS con tutti marker, LSan
disabilitato causa ptrace. CMake non eseguito localmente, target gate non
lanciato da questo ramo. Nessuna GHA avviata.
