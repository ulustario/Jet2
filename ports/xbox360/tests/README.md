# Fixture aggregato asset Xbox 360

Questo target indipendente unisce i sei test già esistenti, preservando anche i loro eseguibili standalone. Non carica il gioco e non emula il ciclo di gameplay; usa solo dati costruiti matematicamente. È un gate di regressione dei decoder condivisi con i loader effettivi.

## Avvio

Con CMake 3.25+, sul PC:
```sh
cmake -S ports/xbox360/tests -B build-assets -DJET2_ASSET_SCALE=1
cmake --build build-assets -j
ctest --test-dir build-assets --output-on-failure
```
Con la stessa toolchain xsdk già usata dal port:
```sh
cmake -S ports/xbox360/tests -B build-assets-ppc \
  -DCMAKE_TOOLCHAIN_FILE=/percorso/xsdk/cmake/xsdk.cmake \
  -DXSDK_TOOLCHAIN=/percorso/xsdk-gcc -DJET2_ASSET_SCALE=1
cmake --build build-assets-ppc -j
```
L'XEX risultante ha nome target `jet2_360_asset_fixture`. Il job Xenia deve controllare **tutti** i marker e l'uscita guest pulita, non solo il codice di uscita del processo host:

- JET2_ASSET_MISSION PASS
- JET2_ASSET_ENEMY PASS
- JET2_ASSET_EFFECT PASS
- JET2_ASSET_MISC PASS
- JET2_ASSET_MARK PASS
- JET2_ASSET_EVENT PASS
- JET2_ASSET_DENSE PASS
- JET2_ASSET_FIXTURE PASS

Le assert sono attive anche in Release (`-UNDEBUG`, guardia `#error`). Il log guest usa `xsdk_log_write` in target. Nessuna dipendenza da Vulkan/GPU, ISO, rete o audio. I test originali individuali continuano a compilare da soli quando `JET2_ASSET_FIXTURE_GATE` non è definito.

## Carico sintetico scalabile

`JET2_ASSET_SCALE` è configurabile da 1 a 4. La scala 1 è il carico iniziale; 4 è stress intenzionale. **Non disponiamo di una misura delle risorse dei livelli originali**: i conteggi sono esempi densi e ripetibili basati sul layout e sui limiti del codice effettivo, non profili misurati del disco commerciale. Il decoder geometrico usa schema FVF XYZ/NORMAL/TEX1, indici a 16 bit, nodi con link validi e numeri finite inventati; ogni componente di ogni vertice e ogni indice è verificato dopo l'operazione.

| Carico | Scala 1 | Scala 4 | Limite/interpretazione |
|---|---:|---:|---|
| Nodi modello | 64 | 256 | decoder massimo 16384 |
| Vertici e indici (ciascuno) | 261888 | 1047552 | 4092 per mesh, WORD <65536, 32 B per vertice |
| Input modello | 8914448 B | 35657744 B | singola sezione <64 MiB |
| Input + copia modello simultanei | 17828896 B | 71315488 B | minimo payload, esclusi metadata/allocator; ~17/68 MiB, non una misura RSS |
| Risorse Mission | 512 | 2048 | <=65536 descrittori per lista, 8 chiavi per record |
| Chiavi Mission | 4096 | 16384 | verifica lookup e valore normalizzato, anche byte raw header |
| Parametri Effect | 256 | 1024 | <=4096, 0x66C byte nativi per record (handle azzerati, pad raw preservati) |
| Mark entry | 128 | 128 | capacità gruppo 137, keys 64/256 per entry |

Il workload elabora i gruppi in sequenza per mantenere memoria sotto controllo. Le prove precedenti restano responsabili dei casi malformati/troncati, riferimenti non validi, disallineamento e rollback; la prova densa aggiunge carico normale di copia, validazione, parsing e confronto. La geometria visiva e le collisioni sono formati distinti nel gioco, quindi questo fixture non misura la prestazione del renderer o del motore collisioni durante il gameplay.

## Stato verifica

Host GCC 14.2, compilazione TU separati con `-std=c++20 -Wall -Wextra -Werror -UNDEBUG -fno-strict-aliasing -fsanitize=address,undefined -fno-omit-frame-pointer -O1`, scale 1 e 4 completate con tutti i marker e nessuna segnalazione sanitizer (LSan disabilitato). CMake non installato nell'ambiente host verificato, quindi invocato direttamente g++ con gli stessi flag e definizioni, non CMake. PPC/Xenia: da compilare ed eseguire sul target; aggiornare da esito reale. Non vengono inclusi asset di JSRF o altri giochi; asset provenienti da una copia autorizzata potranno essere testati separatamente in locale.
