# Lifetime I/O Xbox 360

La tabella HANDLE non è il descriptor POSIX. Sul percorso nativo un'operazione
sincrona mantiene una reference al File finché la syscall non è terminata.
CloseHandle rimuove immediatamente il relativo slot, ma libera il descriptor
solo dopo l'ultima reference (incluse quelle di DuplicateHandle). Il lock
globale non rimane bloccato durante I/O. Non viene introdotta cancellazione
asincrona né serializzazione automatica del cursore condiviso tra duplicati.

Test host deterministico: intercept della sola syscall read con linker --wrap.
Il reader entra nella syscall, il main chiude il suo HANDLE e apre un secondo
file, poi sblocca il reader. Ripetuto 30 volte, verifica i dati distinti dei
due file. Il test usa il vero archivio native services, non una simulazione
di ReadFile o CloseHandle. Il probe filesystem verifica anche DuplicateHandle,
chiusura dell'originale e lettura tramite il duplicato. Nessun asset del gioco.
La verifica PPC/Xenia resta separata e necessaria.
