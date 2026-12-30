# Lettori file e worker alertable nativi

- `native32_async.py` altera solo lo staging Xbox: Offset64 high/low su BE,
  letture offset packed via memcpy, EOF deterministico, copie della cache
  limitate ai byte realmente letti e all'EOF. Il port desktop non cambia.
- CAlertableThread nativo usa HostTrySuspendAlertableThread: pausa APC
  cooperativa nel proprio wait alertable, errore esplicito se impossibile.
  Non viene introdotta sospensione arbitraria tra thread.
- ReadFileEx usa syscall sincrona + callback al prossimo wait alertable del
  thread chiamante. Il callback riceve il numero effettivo di byte, compreso
  zero/ERROR_HANDLE_EOF; GetOverlappedResult non dichiara successo su EOF.
  Nessuna cancellazione asincrona né coda I/O concorrente implicita.

Test eseguiti: staging stretto sui quattro sorgenti originali e offsetof
compile-time LE/BE simulato (host); runtime host reale, UBSan: lettura parziale,
EOF e stato completion, nessuna callback anticipata o su thread errato, pause
e resume cooperativi; l'intera regressione native services supera dieci marker.
Il test BE numerico e l'esecuzione PPC/Xenia restano necessari.
