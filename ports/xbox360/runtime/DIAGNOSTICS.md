# Diagnostica nativa bootstrap Xbox 360

Linkare host/xbox360/native_diagnostics.cpp in luogo di host/log.cpp e,
per il bootstrap, host/specs.cpp. Non includere l'header xsdk/kernel.h
nelle TU XTL; questo file non usa windows.h. Usa il log già inizializzato
da xsdk (xsdk_log_write), non aggiunge una rete o servizio esterno.

- HostLog, HostLogEnded, HostFatal effettivi: formato limitato 512 byte,
  truncation marcato, fatal registra stack del thread corrente + recorder,
  _exit(1) realmente termina. Niente nuove allocazioni C++ nel percorso
  di formattazione fatal.
- HostEvent/HostGameEvent: ring 512×192 byte, monotonic timestamp ms,
  lock pthread; HostFrameRecord registra il conteggio dei present (non
  simula lo stato missione/input del recorder desktop). Copia snapshot
  tramite trylock e scrive dopo unlock, evita deadlock con lock recorder;
  HostLogCopy copia coda max 256 KiB log nativo + recorder.
- sys::Backtrace usa _Unwind_Backtrace/_Unwind_GetIP del libgcc (xsdk
  registra .eh_frame prima dei costruttori). sys::image deriva dal
  linker script xsdk.ld (0x82000000), offset solo quando IP entro
  xsdk_jit_end; altrimenti log indirizzo esterno. HostDumpThread usa
  KernelFrames reale: cross-thread unwind non supportato e lo dichiara.
  HostDumpOtherThreads usa inventario reale KernelOtherThreads.
  Non è un crash handler asincrono: niente finto OnCrash.
- sys::ThisMachine interroga sysconf per thread hardware e pagine fisiche
  (6 e 512 MiB attesi sul target), HostMachine include GPU se il renderer
  l'ha impostata. sys::Start logga una volta, niente seconda init xsdk.
- HostSpecs ritorna false: autotuning desktop non implementato nella
  configurazione fissa target. HostCrashTest registra esplicitamente
  richiesta non supportata se JSRF_CRASH viene impostata. Non aggiunge
  opzioni di prestazioni o fake errori di memoria.

Host tests compilati C++17 -Wall -Wextra -Werror -pedantic, pthread,
JET2_XBOX360_TARGET=1, JET2_DIAGNOSTICS_HOST_TEST=1,
JET2_INTEGRATED_PROBE=1, con sys_runtime.cpp e diagnostics_probe.cpp,
diagnostics_host_support.cpp (mock del solo endpoint xsdk log e inventario
thread), diagnostics_host_test.cpp. In include path host test usare
symlink soltanto xsdk/include/xsdk come già negli altri gate.
UBSan e ASan PASS (LSan disabilitato causa ptrace): unwind reale corrente,
sysconf, ring wrap, log bounded e concorrente, HostFatal in subprocess
esce status 1, non finge cross-thread unwind. Syntax check ramo target
senza macro host PASS.

Target: native_diagnostics.cpp + sys_runtime.cpp e kernel.cpp/set di
memoria già usati dalla suite, diagnostics_probe.cpp (JET2_INTEGRATED_PROBE
se serve). Non collegare diagnostics_host_support o stub HostFatal/HostLog
duplicati; usa il logger vero. Chiamare run_diagnostics_probe() -> marker
XENON_DIAG PASS. Probe crea file temporaneo diagnostico esclusivo
game:/jet2_diag_probe.txt, verifica copia del recorder e rimuove solo il
file creato. Non eseguito su Xenia direttamente: nessuna GHA avviata.
