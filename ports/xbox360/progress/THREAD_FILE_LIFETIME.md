# Lifetime thread, HANDLE e descriptor sul target

## Limite confermato nel pin xsdk

Il codice xsdk `src/file.c` contiene FILE_SLOTS=32, FIRST_FILE_FD=3.
Il file `src/socket_private.h` colloca i socket da XSDK_FIRST_SOCKET_FD=35.
Claim del descriptor usa compare-exchange; quando non trova slot restituisce
EMFILE. Il pool è del CRT nativo, condiviso con file/stdio che non passano
dai nostri HANDLE. La tabella HANDLE di Jet2 è dinamica ma non rende
illimitati i descriptor reali. Non abbiamo aumentato il pool: i numeri
sono accoppiati anche alla mappa fd dei socket e FD_SETSIZE.

Il [port Sonic3AIR-X360 descrive un guasto di esaurimento descriptor](https://github.com/MDashK/sonic3air-xbox360/blob/main/x360/README.md#lost-music-and-saves-during-play-1910)
su un runtime differente. Nel nostro caso il rischio è confermato dal pin
xsdk stesso, indipendentemente da quel report.

## Correzioni native

- FileLease mantiene il descriptor vivo fino a fine syscall, ora anche
  lock per File (duplicati condividono la posizione). Il raw xsdk
  read/write/lseek non serializza la posizione a 64 bit del FileSlot;
  il lock per file impedisce che due thread usino lo stesso cursor offset.
  Il lock HANDLE globale non viene mantenuto durante I/O o attesa del
  lock per file. File separati rimangono indipendenti. Anche pread/pwrite
  sono serializzati sullo stesso File per evitare race con truncate; non
  si introduce alcuna cancellazione asincrona.
- EMFILE nativo viene tradotto a ERROR_TOO_MANY_OPEN_FILES=4, non errore
  generico. KernelFileHandleStats riporta quanti HANDLE file pubblici,
  descriptor posseduti da File e close falliti. Non conta raw stdio/SDK
  esterni; non è un censimento dell'intero processo, e durante I/O concorrente
  è uno snapshot diagnostico.
- Prima i pthread completati venivano raccolti solo alla creazione del
  thread successivo. Ora CloseHandle di un thread terminato separa il
  record mantenendo i riferimenti dei duplicati, fa join fuori dal lock
  globale e rilascia stato nativo. Il duplicato conserva exit code e wait
  concluso; priorità e ResumeThread su terminato falliscono. Un thread
  il cui ultimo HANDLE è chiuso mentre gira non può fare join di se stesso:
  viene raccolto da successivo spawn, CloseHandle di thread terminato o
  drain esplicito finale. KernelActiveThreads/PendingThreadJoins distinguono
  thread effettivamente creati dall'ABI da quelli già terminati/in join.
- Il bootstrap acquisisce baseline dei contatori prima di iniziare. Dopo
  il rilascio reale dei servizi, esegue il drain e segnala eventuali
  differenze di thread, join, HANDLE/descriptor ed errori close. Non finge
  una pulizia riuscita. Thread audio direttamente SDK/CRT e file raw non
  sono inclusi; i loro provider devono comunque fare join/close espliciti.

## Prove

`ports/xbox360/runtime/thread_reap_probe.cpp`: 32 thread conclusi con
HANDLE duplicati, chiusura originale con valore uscita conservato,
ultimo HANDLE chiuso mentre attivo e drain dopo terminazione.
`XENON_THREAD_REAP PASS` ripetuto quattro volte host UBSan, quindi tre
volte in suite del nuovo lock file.

`ports/xbox360/runtime/file_descriptor_probe.cpp`: dodici cicli di
apertura fino a 33 candidati, chiusura/ripristino di un posto, verifica
baseline a ogni ciclo; due thread leggono lo stesso descriptor duplicato,
128 byte ognuno consumato una sola volta complessivamente. Host apre 33
perché Linux non ha il cap xsdk: nessuna pretesa di aver misurato i 32 sulla
console. Target deve trovare esaurimento <=32, codice EMFILE tradotto
correttamente e posto recuperabile. Tre esecuzioni host PASS.

Il precedente test deterministico di CloseHandle durante read syscall
(30 riutilizzi) rimane PASS con il nuovo lock. Suite servizi nativi host
10 marker PASS. Staging e compilazione effettiva dei tre TU bootstrap
con nuove verifiche baseline PASS su host. Gate PPC/Xenia e test con
scena/music load reale sulla console restano da eseguire.

La precedente prova target XENON_ASYNC è invece confermata: artifact
18249814211 contiene callback parziale/EOF, pausa cooperativa e
XENON_NATIVE_SERVICES PASS, con exit: status 0 nel log guest e conferma
Xenia title exit. Non prova ancora questa nuova modifica né FileLogical/
CPU_STRESS.
