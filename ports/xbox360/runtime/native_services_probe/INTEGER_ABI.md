# ABI LARGE_INTEGER PPC32

host/posix/windows.h precedentemente manteneva LowPart prima di HighPart
anche su PPC big-endian: la metà numerica di QuadPart veniva scambiata
quando letta attraverso la union, ad esempio GetFileSize (non Ex),
SetFilePointer o ULARGE_INTEGER del disco. Il layer XTL staged del gioco
aveva già l'ordine BE corretto, ma il servizio host no.

Guard solo JET2_XBOX360_TARGET + byte order nativo BE: HighPart (signed
LONG per LARGE_INTEGER) a offset 0, LowPart a offset 4; anche la
struttura nominata .u. Desktop e host audit little-endian invariati.
FILETIME e OVERLAPPED hanno campi espliciti, non alias: invariati.
Native service probe verifica dimensione/offset e lettura/scrittura
numericamente sia signed (anche negativo) sia unsigned QuadPart, marker
XENON_INTABI PASS. Filesystem probe ora usa GetFileSize e SetFilePointer
oltre a Ex; storage verifica anche le due metà degli output disco.
Host Linux UBSan archive suite PASS, e syntax/layout con macro BE
simulata conferma offset (non una prova runtime BE). Il gate target
verificherà realmente l'alias PPC, nessuna GHA avviata.
HostLogLine C export inoltra via HostLog nativo con format "%s" per
middleware CRI, non è uno stub.
