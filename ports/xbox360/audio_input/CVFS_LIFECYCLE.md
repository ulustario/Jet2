# CVFS/WXCI: lifecycle reale

L'apertura dei file sciolti locali deve funzionare anche con cache WXFC vuota:
la cache non e' obbligatoria. Il ramo PPC32 passa a HostCreateFile senza
segnalare errore solo per miss della cache. Se fallisce il file nativo, l'errore
resta visibile.

Il callback interno CVFS ora inoltra davvero il testo al callback utente, con
la firma corretta, invece di lasciare un parametro indefinito. Il buffer
di lettura viene passato come puntatore. Init/finish sono bilanciati, il
teardown chiude i file CVFS prima di distruggere la cache, cancella gli slot
device e il callback utente. Formattazione degli errori limitata ai buffer
originali, senza usare un nome file come formato printf.

WXCI target riserva gli slot durante open e close, non accetta richieste su
slot chiusi, non modifica la posizione durante un trasferimento e non tiene
la lock CRI durante l'I/O nativo. Il worker resta proprietario del buffer/handle
finche' il trasferimento termina; niente callback APC pendenti.

Il probe reale ora comprende anche il dispatcher CVFS, cache WXFC vuota,
apertura/lettura numerica su D:, errore missing.dat inoltrato al callback,
teardown con file ancora aperto e nuova inizializzazione. Il file sintetico
temporaneo e' di 2051 byte, non musicale. Nessun dato del gioco. Probe marker
JET2_WXCI_NATIVE_PROBE_PASS rc=0. 44 unita' C passano ancora sintassi LP64/32
freestanding con assert ABI; probe C++ sintassi host PASS. XEX da verificare.
