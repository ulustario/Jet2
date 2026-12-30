# FileManager: lettura logica su Xbox 360

Il backend nativo usa syscall sincrone e una notifica di completamento
compatibile XTL. BeginReadFromPath del gioco conserva il percorso originale,
la scelta D/A/Z e il flag pending, ma ottiene la dimensione 32 bit con
HighPart verificato, rifiuta file vuoti o più grandi di ssize_t PPC32, legge
esattamente i byte logici e pubblica il buffer soltanto dopo esito completo.
Un file troncato durante la lettura restituisce FALSE e libera la memoria.

FinishRead non sovrascrive InternalHigh con la quantità di una scrittura
cache arrotondata. Mantiene il marker ~ della cache titolo, copia i byte
logici, verifica quantità e flush; su scrittura fallita rimuove il file
incompleto e il marker creato. Nessun errore di cache invalida il buffer
già letto. Le chiamate desktop non vengono modificate.

Fixture reale host del servizio I/O: XENON_FILE_LOGICAL PASS (dimensione
PPC32, risultato parziale rifiutato, contenuti esatti letti), tutta la suite
native services UBSan 11 marker PASS. Il TU originale FileTypeReaders
staged compila in audit host con dichiarazioni FindFirstFileA/FindClose
temporanee corrispondenti al backend reale; il proprietario ABI deve
integrare le dichiarazioni XTL canoniche. Non è stato eseguito il gioco
con file commerciali. Il gate PPC/Xenia resta necessario.
