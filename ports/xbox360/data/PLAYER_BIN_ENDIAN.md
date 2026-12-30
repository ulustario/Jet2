# Player.bin e shared animations: contenitore completo dei quattro gruppi

La struttura originale PlayerFileLoaders.cpp descrive quattro sezioni: 0 parametri, 1 motion, 2 camera, 3 tabelle. Xbox360PlayerBin.hpp le gestisce tutte con SectionCursor, le dimensioni relative ai contenitori e il toolkit già testato.

- Parametri: PlayerFile.hpp definisce PlayerStats e probePoints fino a 0xB40; collider a 0xB40 (offset relativo, count, quattro float) e ColliderSpherePart da 0x24; animationParts da 0xB58 a 0x1328 sono BYTE, AttachPoint fino a 0x1648 contiene scalari 32-bit, dieci PlayerPart da 0x250 hanno campi numerici iniziali e otto PlayerPartBone da 0x20. Copia nativa solo per i campi numerici dichiarati, pad e array byte invariati. Il collider deve stare nel payload extra oltre il blocco fisso 0x2D68 ed essere allineato.
- Tabelle: PlayerTables prefix 0x900 di scalari 32-bit; 31 record frameFlagList e count a 0xAF0; verifica ogni lista attiva e i quattro BYTE per frame, che rimangono invariati. Offset relativi nativi, non puntatori. Il limite fisso 0xAF4 e la dimensione delle parti sono verificati anche con static_assert dei tipi reali nel wrapper.
- Motion/camera: riuso di load_misc_animations con indici 1/2, conversione completa già implementata; rollback dei parametri/tabelle se una successiva animazione fallisce. Ownership registrato sui payload originali solo dopo successo, anche per tabelle e parametri. Le copie intermedie mantengono gli offset relativi. Dopo l’ultima validazione, `load_player_bin` converte su PPC32 il campo `collider.parts` e i puntatori delle sole liste attive, ciascuno rispetto alla propria copia. Gli offset nulli restano nulli. Il percorso wide a 64 bit conserva gli offset. Il rilascio deve chiamare WideBlockFreed per ogni blocco come previsto dal port originale, incluso il nested ownership.
- I quattro call site reali dei due state machine (ParsePlayerBin e ParseSharedAnims subito dopo FinishRead) sono sostituiti su BE tramite wide.py; fileSize acquisito dal reader. Il percorso PC resta invariato. Su fallimento resta lo stato originale e non viene pubblicato output parziale.

Assunzioni: i record collider sono oltre la struttura fissa, i flag fuori dal blocco tabelle, i record di section sono crescenti. Da verificare sui dati autorizzati. Non include Player.dat, mesh, texture o audio; nessun asset reale.

## Test
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined ports/xbox360/data/player_bin_endian_test.cpp -o /tmp/player-bin
/tmp/player-bin
```
Fixture sintetica disallineata di tutti i quattro contenitori; float/int signed, collider, pad e flag byte, motion/camera, origine ownership, offset/count invalidi e rollback. Il test usa due basi distinte e controlla che la lista nulla e quella inattiva restino intatte. Su PPC32 legge i dati tramite i puntatori materializzati. L’esito delle esecuzioni è registrato nel [documento vivo](https://github.com/ulustario/Jet2/blob/xbox360-progress/ports/xbox360/PROGRESS.md).
