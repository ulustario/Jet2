# Salvataggi locali target e firma Jet2

Estensione del bridge storage. Il bootstrap richiede
CXboxSaveManager::SaveDataExists e quindi XCreateSaveGame/OpenExisting;
non dipende più dal cloud HostSyncGate. U:/T: -> SaveFolder; titolo
"JSRF Game Save Data" verifica il file JSRFDATA.SAV (non basta che esista
la directory); OPEN_ALWAYS/CREATE_NEW restituiscono il percorso del
contenitore, non creano un falso salvataggio. Gli slot graffiti (titolo
ASCII generato dal gioco) sono cartelle sotto $graffiti, componenti massimo
42 caratteri, sanitizzazione come PC. Path buffer troppo piccolo rifiutato.
XDeleteSaveGame elimina solo JSRFDATA.SAV oppure i due file previsti della
slot graffiti (save.dat, SaveImage.xbx) e la cartella se vuota; non elimina
ricorsivamente dati estranei, né la radice save. Stato errore reale dal
filesystem. Memory unit originali non implementate: XMountMUA e XUnmountMU
ritornano DEVICE_NOT_CONNECTED, nessuna finta riuscita.
HostGetDiskFreeSpaceEx azzera output su errore perché il gioco legge almeno
un valore anche quando l'API fallisce (CModel.cpp).

XCalculateSignature{Begin,Update,End} usa il FNV già presente nel desktop
Jet2, firma 5 parole little-endian esplicite, indipendente dal byte order
PPC e dall'allineamento del buffer. Handle invalidi/null e flag non
supportati rifiutati, End(NULL output) libera il contesto come previsto
dal call-site di errore. HostSignatureCompare target confronta solo byte
esatti, non accetta firme console che non siamo in grado di verificare.
Non si pretende equivalenza alla funzione con chiave Xbox originale,
né compatibilità dei payload salvataggio tra architetture: schema endian
del payload rimane un fronte separato. Desktop invariato.

Gate integrato nel run_storage_probe() (solo XEX diagnostico):
apertura save inesistente -> fallisce, OPEN_ALWAYS restituisce U:, creazione
file vero -> trovato, CREATE_NEW -> ERROR_ALREADY_EXISTS, XDeleteSaveGame ->
non trovato; operazioni analoghe su graffiti, cleanup, MU non disponibile.
Firma di "abc" in due update confrontata con costante 20 byte nota
(51 dc 33 6a ...), buffer disallineato e guard di testa/coda, mismatch
rifiutato, End senza output. XENON_SAVE PASS prima di XENON_STORAGE PASS.
Il test host collega le fonti effettive come in STORAGE.md: UBSan e ASan
PASS (LSan disabilitato causa ptrace); syntax desktop PASS con warning
preesistente XLaunchNewImageA. Target non ancora eseguito; nessuna GHA.
