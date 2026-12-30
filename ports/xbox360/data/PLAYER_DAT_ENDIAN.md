# Player.dat: parser completo nella state machine BE

WideParsePlayerDat usa le 10 sottosezioni di ParsePlayerDat tramite player_dat_records, prepara tutte le copie part-key (count esplicito) e i ModelNodes sized prima di creare oggetti del gioco. I modelli CLayeredModel / CGizaModel / CShadowModel mantengono flags, Create/CreateWithOutline, partTextures, stage key e drawMode originali. Modello normalizzato posseduto fino al Create; i buffer/materiali e copie di part sphere sono costruiti da CModel come nel port esistente. Rifiuta tabelle già popolate. RAII libera modelli, chiavi e texture acquisite se un'operazione fallisce; pubblica solo dopo registrazione finale. CModel::Create è void: non può confermare ogni allocazione/errore interno del renderer, che richiede prova runtime.

Xbox360PlayerTexture.hpp valida il record da 0x20, width power-of-two, formato, tipo, mip count e dimensione payload prima di toccare la GPU. Per BC il loader storico non carica width<4, quindi si limita la catena ai mip >=4. Formati/volume correttamente dimensionati, texture dati/file handle e render target/depth non accettati nel parser. Il contenuto pixel (incluso BC) resta byte raw, nessuno swap. Il backend deve convertirli/tiling al confine GPU. TextureDesc riordina i WORD solo su BE per preservare la semantica interna di dimensions (width nei 16 bit bassi), senza cambiare TextureRecordDisc. CTextureSlots::ParseTextureSized registra il nodo/slot solo se LoadTexture restituisce successo, gestisce il riferimento a chiavi esistenti, e rilascia texture parziale su errore. LoadTexture legacy non verifica ogni singolo livello: l'upload effettivo è da validare sul target.

I due call site ParsePlayerDat dei due state machine entrano nel percorso BE dopo FinishRead e con fileSize; su errore non avanzano stato, PC conserva la chiamata originale. Rilevamento di duplicati e preflight impediscono scrittura parziale delle tabelle. Aggiunto controllo del totale allocato per ModelNodes anche in caso di parti condivise ripetute.

## Test sintetici
```sh
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined ports/xbox360/data/player_texture_test.cpp -o /tmp/player-texture
/tmp/player-texture
g++ -std=c++17 -Wall -Wextra -Werror -pedantic -fsanitize=address,undefined ports/xbox360/data/model_endian_test.cpp -o /tmp/model-endian
/tmp/model-endian
```
Fixture BC1 8x8, riduzione mip, RGBA, volume, byte invariati, input troncato e invalidi; aggiornata fixture Player.dat col count chiavi. Sintassi GCC C++17 PASS e nuovo blocco trasformazioni Python sintatticamente valido. Necessari build del sorgente gioco generato, prova runtime target e dati autorizzati; nessun asset reale incluso. Renderer upload/tiling e decoder formati raw in host/textures.cpp coordinati con agente GPU; supporto stride padded coordinato SIMD (resta strict finché integrato).
