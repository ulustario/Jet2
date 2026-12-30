# Runtime time/locks/thread Xbox 360

Base: b7102f93ef1ebd37e5f9bf61697d4e6208ee036f. Nuovo file host/xbox360/sys_runtime.cpp implementa le API già dichiarate da host/posix/sys.h, non un'interfaccia separata per il test.

## Agganci reali

- Nanoseconds usa CLOCK_MONOTONIC con controllo errori/overflow; Rest usa nanosleep (retry EINTR) e sched_yield se zero.
  I wrapper Win32 GetTickCount, QueryPerformanceCounter, SleepEx e i deadline di kernel.cpp continuano a usare queste API.
- RecursiveLock usa pthread_mutexattr/PTHREAD_MUTEX_RECURSIVE; Condition usa pthread_condattr_setclock(CLOCK_MONOTONIC),
  wait assoluto con ETIMEDOUT distinto dagli altri errori, WakeOne/WakeAll. sys::Lock in modalità target controlla gli errori
  e distrugge il mutex al termine del lifetime: xsdk alloca un critical section nativo al primo uso (src/pthread.c).
- StartThread usa pthread_attr_setstacksize e pthread_create; una barriera interna pubblica pthread_t prima che
  il figlio chiami ThisThread. Rifiuta con ENOTSUP lo stack caller esplicito, non supportato da xsdk.
  KernelCreateThread e la pulizia s_ended in host/posix/kernel.cpp, solo se JET2_XBOX360_TARGET, non allocano/rilasciano
  lo stack del gioco: il pthread nativo lo gestisce. EndThread usa pthread_exit e JoinThread pthread_join.
- Park/Go sono un gate cooperativo con predicato atomico suspended, mutex e condition condivisi (nessuna perdita del wake).
  L'avvio CREATE_SUSPENDED è gestito da ThreadMain prima della routine; HostCreateThread per il target non usa il
  workaround Windows del DLL attach e usa direttamente CreateThread.
- Il layer non finge di supportare SuspendThread esterno arbitrario. Su target kernel.cpp ritorna DWORD(-1)
  e ERROR_NOT_SUPPORTED (=50) senza modificare il contatore se il thread esterno non è già sospeso.
  Self-suspend e incremento di un contatore già sospeso restano supportati; ResumeThread decrementa e sveglia.
- HostSuspendThread (hook CAlertableThread) sul target usa QueueUserAPC, facendo parcheggiare il worker
  nel prossimo wait alertable, e attende il contatore effettivo. Non forza sospensione asincrona. È un helper void
  del gioco: registra un errore se event/APC non sono disponibili, non può imporre al chiamante un codice di errore.
- SetThreadPriority, in target, usa TryPriority/pthread_setschedparam e pthread_getschedparam; restituisce errore
  se il set o il readback fallisce, e memorizza la priorità effettiva letta (xsdk può clampare).
  Frames restituisce 0, come nel port POSIX, perché non è stato dimostrato l'unwinding cross-thread.

## Limiti

Asynchronous Stop non è definito: pthread_kill/sigaction non sono implementati dallo SDK. Non introdurre funzioni
fittizie. Il guard JET2_XBOX360_TARGET esclude la chiamata a Stop da kernel.cpp. I call-site che richiedono vera
sospensione arbitraria (es. alcuni ADX) devono essere adattati a safe point, non autorizzati a credere in un falso successo.
HostSuspendThread può aspettare indefinitamente se il worker non raggiunge il wait alertable, come il percorso originale.
La futura integrazione CRT deve conservare KernelCritical/lifetime delle risorse e separare allocator del gioco e servizi.
Non toccati malloc/new, backend audio, controller, filesystem, path, processi, crash handler o render.
Non implementati questa volta VirtualQuery/IsBadReadPtr/GetSystemInfo, SoundThread, placement dei worker sui core (xsdk
avvia i pthread sullo stesso hardware thread del creator); ciascuno richiede un passaggio separato.

## Test host

Linux: test delle primitive con macro target usando il vero header sys.h e il nuovo sys_runtime.cpp:
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -DJET2_XBOX360_TARGET=1 -pthread -fsanitize=undefined \
  host/xbox360/sys_runtime.cpp ports/xbox360/runtime/runtime_host_test.cpp -o /tmp/runtime_test
/tmp/runtime_test
```
Ripetuto ASan senza leak checker: entrambi PASS. Controllo clock/sleep, wait temporizzato monotono, lock ricorsivo,
WakeAll sei waiter, thread nativo sospeso/ripreso/atteso, 42 sessioni incluse creazioni concorrenti.

Test di integrazione delle funzioni del codice host esistente, con backend target attivato. Linka davvero kernel.cpp,
threads.cpp e sys_runtime.cpp; stub solo per KernelHeapAlloc/Free (calloc/free host), HostFatal e per impedire
esplicitamente che il test usi il vecchio buffer dello stack. Questo link usa il garbage collector delle sezioni per
escludere sottosistemi non ancora portati:
```sh
g++ -std=c++20 -D__stdcall= -D__cdecl= -DJET2_XBOX360_TARGET=1 -Ihost/posix -Ihost -pthread \
  -ffunction-sections -fdata-sections -Wl,--gc-sections -fsanitize=undefined \
  host/posix/kernel.cpp host/threads.cpp host/xbox360/sys_runtime.cpp \
  ports/xbox360/runtime/kernel_thread_host_test.cpp -o /tmp/thread_test
/tmp/thread_test
```
PASS anche ASan: clock Win32 e sezione critica ricorsiva, create sospeso/ResumeThread, reject vero SuspendThread esterno,
park/resume APC con SleepEx alertable, priority con readback, chiusura thread/exit code, avvio successivo e join.

## Gate PowerPC

Target CMake jet2_360_runtime_probe oppure integrare runtime_probe.cpp + host/xbox360/sys_runtime.cpp nel probe comune
con JET2_XBOX360_TARGET=1 e JET2_INTEGRATED_PROBE; chiamare run_sys_runtime_probe().
Atteso marker XENON_SYS PASS e uscita 0: verifica primitive realmente eseguite su PowerPC, non ancora l'intero kernel.cpp.
Non eseguito su Xenia/hardware in questo ramo. Nessun workflow avviato.
