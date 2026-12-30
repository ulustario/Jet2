# Misc.bin: vista bounded e decoder animation integrati nel loader reale

- Xbox360MiscBin.hpp usa SectionCursor a due livelli: le entry top-level 0 e 1 contengono le tabelle motion e camera. Ogni offset/size è letto esplicitamente little-endian e limitato al suo contenitore; i record vuoti non vengono dereferenziati, il prefisso camera di 8 byte viene rimosso solo dopo il controllo.
- La vista mantiene i puntatori ai byte originali, senza relocation o doppio swap. Decodifica motion e camera già implementate in blocchi nativi indipendenti. Non pubblica alcun puntatore né WideOwn finché tutti i record d'interesse non sono stati decodificati; su errore libera tutte le copie intermedie. Non registra due volte uno slot non vuoto.
- WideParseMiscBin è chiamato direttamente da FileManager::readMisc subito dopo FinishRead tramite x64/wide.py su big-endian soltanto. Il parser PC storico resta invariato. La lunghezza è FileManager::fileSize, valorizzata da BeginReadFromPath; x64/edits.py già aggiorna fileSize anche da cache (non duplicato). Il percorso della cache originale può arrotondare il file al settore: questo è il limite allocato/riposto, non necessariamente la lunghezza logica prima del padding. Il fallimento non fa avanzare miscReadState e lascia al timeout/esistente il controllo, senza pubblicare tabelle parziali.
- WideOwn riceve il vero indirizzo del payload originale (non l'indirizzo della vista) e mantiene il ciclo di vita del blocco sorgente.
- animation_sections supporta indici differenti per Player (1/2), ma il parser Player contiene anche tabelle, statistiche e altri tipi non decodificati: non viene ancora attivato. Misc.dat, il resto dei contenitori e il target completo del gioco rimangono aperti.
- Verificare su dati autorizzati la disposizione delle sezioni e il fatto che le catene originali siano crescenti. Nessun asset del gioco incluso.

## Test host
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined ports/xbox360/data/misc_bin_endian_test.cpp -o /tmp/misc-endian
/tmp/misc-endian
```
Fixture sintetica disallineata con radice, due sottosezioni, motion e camera prefissata, ownership origin corretto, immutabilità, rifiuto duplicati, payload/offset/next malformati e rollback su camera corrotta dopo motion valida. Sintassi GCC C++17 PASS e sintassi del nuovo blocco trasformazione Python PASS. Esecuzione host e PowerPC da verificare.
