# Model / Player.dat: conversione dei dati numerici

Xbox360Model.hpp implementa copy_model_section, per il modello originale RelocateModel e i layout di WideFiles.hpp/MeshDescription.hpp. Il modello non è un FileSection ordinario: il count è nel suo header 16 byte e seguono direttamente nodi da 0x80 byte, gli offset sono relativi al primo nodo.

- Verifica nodi/albero (nessun ciclo, link allineati e in range, nodi raggiungibili), MeshDescription da 0x20, vertici, indici a 16 bit, PackedMaterial da 0x14, ModelPart da 0x20 e sphere. Limite 64 MiB/16384 nodi. Indici validi, part range delle primitive note, material index signed, sphere sentinella preservati.
- model_vertex_stride segue CheckMeshLayout/TexCoordFloatCount/ConvertMeshVertices originali: position 3/4/5 DWORD, normal 3, diffuse/specular uno ciascuno, 0..4 set texcoord con 1..4 float. Blocca layout sconosciuti e stride diverso dal calcolato (il codice originale legge sequenzialmente senza stride; il supporto padding richiede correzione CPU). Colore e blend index packed sono DWORD numerici, non array raw (MUSASHI SkinVertices/ConvertMeshVertices). Mantiene gap/pixel raw.
- Intervalli condivisi dello stesso tipo vengono uniti, sovrapposizioni di tipi incompatibili rifiutate. Ogni swap legge l'input immutabile una sola volta e scrive su copia separata. Il costruttore sized ModelNodes(section,size) su BE usa tale copia e possiede il backing store fino alla fine del build del CModel. Il costruttore PC rimane semanticamente identico.
- player_dat_records mappa le 10 sottosezioni di ParsePlayerDat originale (13,13,1,1,1,1,10,10,10,1 elementi; textureKeys[10] ). Ritorna viste bounded di partTexture keys, modelli e blob texture con solo header letto; copy_player_part_keys decodifica DWORD senza modificare il file. Non scambia texture compressa né carica ancora le texture GPU.
- Il loader Player.dat reale non è ancora commutato: prima bisogna sostituire i suoi loop con questa vista, integrare registrazione texture e assicurare cleanup/errore nei CModel::Create. Non modificare la vecchia via non dimensionata su BE senza adattare tutti i chiamanti. Nessun asset del gioco incluso.

## Test host
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined ports/xbox360/data/model_endian_test.cpp -o /tmp/model-endian
/tmp/model-endian
```
Fixture sintetica disallineata: albero, mesh, DWORD packed, materiale signed, indice WORD, gap raw, rifiuto ciclo/offset/overlap/layout/index/parte troncata, vista Player.dat con texture raw. Sintassi GCC C++17 PASS. Esecuzione host e PowerPC da integrare. Assunzioni conservative (indice senza sentinel 0xFFFF, stride esatto, albero raggiungibile, no overlap tipi) da verificare su dati autorizzati.
