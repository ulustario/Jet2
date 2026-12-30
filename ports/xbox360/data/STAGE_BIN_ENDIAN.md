# Stage.bin: collisioni, rail condivisi e ambiente

Xbox360StageBin.hpp legge StageHeaderDisc 0xA0 e le tre strutture a base relativa distinte. Limita ogni sezione al successivo offset reale o al file. Verifica prima di allocare/copiare.

- Collisioni: gruppi, modelli, transform, vertici a passo 16 byte (quattro float, come in CSysColiManager e NetDoors) e triangle packed 3x10-bit con indici nel range. Tetto count e totale modelli.
- Rails: tutte le 0x400 celle, array di offset, GrindPath 0x24 con nodi 0x18. Percorsi condivisi deduplicati, offset node count validato rispetto al limite e alla sezione; campi vuoti normalizzati a zero solo nella copia.
- Visuals: gruppi, oggetti, matrix, regioni, subregioni, liste visibilità, direction/colour/light zones con campi e padding distinti. Verifica indice modello, tipo oggetto, indice regione e animGroup. Massimo 256 regioni come bitset originale CStageRegions. Mantiene byte pad non numerici.
- Range esatti condivisi convertiti una volta; overlap di tipi/dimensioni incompatibili respinti. Nessun double swap; tutti i valori leggono l'input immutabile.
- WideLoadStageBin costruisce StageBin usando la copia nativa; StageBuilt storico crea gli oggetti effettivi e mantiene riferimenti ai payload convertiti. StageBin possiede la copia esplicitamente e la libera dopo StageBuilt nel distruttore. FileManager::readStage1 usa il nuovo percorso BE subito dopo FinishRead e con fileSize, su fallimento resta lo stato. PC mantiene chiamate/strutture precedenti.
- Questo step non comprende t.bin motion, t.dat extras, modelSet .dat o Map.bin: il prossimo lavoro è adattare ciascun loader. Nessun asset reale incluso. Allocation failure nelle routine storiche StageBuilt e StageBin richiede robustezza ulteriore, anche se dimensioni e offset vengono già verificati.

Aggiornamento coordinato ownership: il callback Player.bin ora passa la dimensione esatta delle copie stats/tables a WideOwnSized, che verrà fornito dall'agente CPU/ownership e deve essere incluso nel merge BE. Gli altri callback rimangono due argomenti o dimensione zero. Non introduce una dipendenza PC.

## Test sintetici
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined ports/xbox360/data/stage_bin_endian_test.cpp -o /tmp/stage-bin
/tmp/stage-bin
```
Fixture disallineata con collision model e indici, path condiviso tra due celle, regioni, oggetti, visibilità, zone e padding raw. Rifiuto indici, offset malformati, overlap, truncation. GCC C++17 sintassi PASS; runtime host e PowerPC da verificare. Assunzioni conservative (sezioni separate, regioni/oggetti nei limiti, overlap esatti solo) da confrontare con dati autorizzati.
