# Deadline monotoni: correzione del timeout anticipato

GitHub run 52763032693 ha mostrato "XENON_SYS FAIL: monotonic timed wait",
dopo un precedente PASS. Causa plausibile e riscontrabile nel codice xsdk
pinnato: pthread.c remaining_until() converte un delta ns in tick NT da
100 ns con divisione intera; il kernel può quindi restituire STATUS_TIMEOUT
prima del deadline PPC. clock_gettime(CLOCK_MONOTONIC) legge il time-base PPC,
non il clock di timeout del kernel. Xenia può amplificare la differenza.
Il log precedente non contiene valori temporali, quindi non consente ancora
di attribuire con certezza la causa. Il warning GetTimeZoneInformation
non riguarda CLOCK_MONOTONIC.

Condition::Wait conserva rigorosamente il deadline assoluto. Con mutex
riacquisito, se ETIMEDOUT è anticipato ripete pthread_cond_timedwait con lo
stesso deadline. Se è già raggiunto restituisce false; errori diversi da
ETIMEDOUT continuano a terminare, segnali/spurious wake restituiscono true
come sempre. In questo modo nessun timeout anticipato è riportato come
scaduto e non aggiungiamo una finestra di tolleranza. Il probe registra
durata effettiva, numero di retry, massimo anticipo e wake spuri; mantiene
il vincolo stretto di almeno 10 ms reali. I contatori sono per-thread e
cumulativi; si evita un lock aggiuntivo. Se il clock monotono smette di
avanzare resta una condizione di errore del runtime/emulatore da indagare.

Host test: GCC C++17 -Wall -Wextra -Werror -pedantic -pthread,
JET2_XBOX360_TARGET=1, -fsanitize=undefined, --wrap=pthread_cond_timedwait.
Compilare sys_runtime.cpp + runtime_early_timeout_test.cpp: inietta 4 timeout
anticipati a chiamata senza modificare clock o mutex, ripete 30 volte,
verifica il vincolo stretto e un segnale reale; PASS 120 retry.
Regression suite runtime_host_test.cpp ASan+UBSan (LSan disabilitato causa
ptrace): 42 sessioni incluse creazioni concorrenti, lock, wakeall, PASS.
Ripetere la suite Xenia per verificare il caso reale e conservare la nuova
diagnostica. Nessuna GHA avviata.
