# Map.bin / Map.dat BE

- Xbox360Map.hpp descrive i due contenitori originali readMap: .bin (part keys, motion, table), .dat (texture, model). Mantiene gli slot vuoti e le dimensioni, preflight dei contenitori bounded, part key count, texture bounds. Nessuna relocation del FileSection.
- I tipi della tabella .bin sono quelli effettivamente letti da FileGet(eFILETYPE_MAP, ...,3,...): stage00 index0 (24 personaggi x 7 float), index6 (39 RoboyMenuRecord da 16 byte con stageIndex 0..13 e page -1..16), path index minor+1 degli altri (D3DVECTOR float, minimo punti dal g_stagePathCounts / g_iStageIndexToId del gioco). Solo parole numeriche documentate, nessuno swap generico di asset. Slot non identificati falliscono chiusi; il layout reale va confermato con dati autorizzati.
- WideParseMapBin prepara e valida tutte le copie, pubblica puntatori solo al successo, registra WideOwn sull'origin nella .bin residente; freeMap originale libera tabelle di puntatori e VirtualFree del file. Map stage00 richiede motion0, table0 e table6 (consumer non protetti).
- WideParseMapDat prepara tutti i ModelNodes sized, verifica che ogni model abbia slot partTextures esistente, registra texture bounded/raw, costruisce CModel con stessi flags del caso 0x15 e partTextures. RAII rollback delle texture e modelli. Nessun puntatore ai dati .dat sopravvive (CModel copia buffer/material/part sphere come nel port precedente); il lettore libera la .dat in stato 0x16. CModel::Create void richiede conferma runtime.
- In MapStageLoaders.cpp, dopo FinishRead + fileSize: stato 2 BE carica tutto .bin e passa a 0xD; 0xE BE carica .dat e passa a 0x16. In caso di errore mantiene stato, PC conserva percorso originale. Aggiunti guard GetMap sui contatori in BE. Aggiornato native32_endian.py selezione strict per i nuovi guard, verificata su tutti 10 file raw. Non ancora eseguito il gioco.

## Test sintetici
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined ports/xbox360/data/map_endian_test.cpp -o /tmp/map-endian
/tmp/map-endian
```
Fixture disallineata di entrambe le radici, slot vuoti, part keys, paths, Roboy e stats con signed/float, model e BC raw, conteggi errati/troncamenti. Sintassi GCC C++17 PASS e native helper strict match PASS. Runtime host/PPC e GPU da verificare. Nessun dato del gioco reale.
