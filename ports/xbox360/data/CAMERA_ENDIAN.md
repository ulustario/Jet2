# Camera + Motion con dimensioni note

`Xbox360Camera.hpp`: costruisce CameraAnim + CameraPath + tutte e quattro le sequenze native in una sola allocazione. Usa il toolkit View; posizione/target sono time LE32 e tre float LE; Z negato come RelocateCameraMotion originale; roll/FOV sono time LE32 e valore signed LE32. Versione 0x1C1 obbligatoria. Verifica header, path, offset/conteggi, overflow, area dei metadati, tempi monotoni e tetto 64 MiB prima dell'allocazione. I canali a count zero diventano null senza dereferenziare offset assenti.

`WideLoadCameraSized` e `WideLoadMotionSized` registrano la copia PowerPC con WideOwn, così il rilascio del buffer sorgente libera la copia (stessa proprietà dei loader wide). Little-endian continua a chiamare il caricatore storico senza modifiche. I casi dimensionati di ParseMiscBin e PlayerFileLoaders vengono collegati tramite le trasformazioni x64/wide.py (6 call site); il payload camera in questi .bin parte 8 byte dopo l'entry, da sottrarre alla dimensione. Sul target reale gli offset e le dimensioni del contenitore devono già essere stati convertiti e verificati: questo commit non converte l'intero FileSection esterno, non abilita automaticamente i generatori per PowerPC e non modifica i chiamanti senza lunghezza. Nessun dato del gioco incorporato.

## Test sintetici
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=undefined ports/xbox360/data/camera_endian_test.cpp -o /tmp/camera-endian
/tmp/camera-endian
```
Tutte e quattro le sequenze, float con segno e inversione Z, roll/fov signed, disallineamento, copia indipendente, canale assente, offset/count fuori limite, header/versione errati e timestamp non monotoni. Sintassi verificata GCC C++17 con warning come errori. Esecuzione host e PowerPC da integrare nel checkpoint di validazione.
