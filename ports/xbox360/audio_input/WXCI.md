# WXCI: letture CRI su Xbox 360

Il backend CRI esistente legge file per settori, tramite ReadFileEx e callback APC.
Il kernel host della 360 esegue gia' la lettura sincrona prima di accodare
il completamento. La variante target effettua quindi questo I/O nel worker
CRI, senza APC pendenti che possano sopravvivere a uno Stop/Close del file.
Restano gli stati WXCI (2 pending, 1 complete, 3 error), l'unica richiesta
attiva e il numero nominale di byte/settori per il decoder. Il vero EOF
parziale viene azzerato nel resto del settore; un risultato corto non
previsto non e' valido. Il numero di byte del file si ricava dal medesimo
handle aperto (dimensione massima signed 32 bit). Le attese non girano in busy loop.
Le stringhe dei percorsi sono limitate agli slot originali.

Solo JET2_XBOX360_TARGET: nessuna modifica al percorso I/O desktop, al codec,
alla frequenza o ai campioni. Il worker continua a usare le primitive
CreateFile/SetFilePointer/ReadFile/CloseHandle del kernel/host storage reali.

Test helper sintetico (nessun dato del gioco):
`cc -std=c11 -Wall -Wextra -Werror -Isrc/CRI ports/xbox360/audio_input/wxci_sector_test.c -o wxci_sector_test && ./wxci_sector_test`
Controlla EOF parziale, short read imprevisto, offset negativi/senza dati,
sovrascritture fuori richiesta e lunghezze percorso. Verificata sintassi C
di WXCI target e desktop con dichiarazioni equivalenti; runtime storage
e CRI completo restano da verificare su Xenia.
