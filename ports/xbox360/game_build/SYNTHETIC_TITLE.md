# Fixture titolo originale: registrazione CFileLoader indice 0

Il gate verifica il caricamento reale da `FileManager::readTitle`; non costituisce un titolo
giocabile, né esegue CPlayDemo, musica, menu, caricamento della missione 0x5A o rendering.
Nessun file del gioco viene ricostruito: i sette modelli sono triangoli artificiali
indipendenti, le texture un blocco BC1 e l'input è neutro.

## Schema verificato dal sorgente
- `TitleFiles.cpp`, `WideFiles.cpp::WideParseTitleDat/Bin`: DAT con due gruppi
  (texture e modello), almeno 7 modelli non nulli; BIN con sette slot di partTextures
  allineati ai modelli (vuoti), e motion[0] valido. Le varianti Title,TitleE,TitleF,
  TitleG,TitleS coprono tutte le stringhe della tabella originale.
- `CTitleScreen.cpp` usa models[0..6] e motions[0]. I modelli hanno una struttura rigida
  MDLB e il movimento artificiale ha un osso, due frame, traslazione X finale 0.125.
- `Xbox360Demo.hpp::demo_plan`, `CPlayDemo.cpp`, `CUncoveredPauseMenu.hpp`:
  demo header con 1 entry, missionCode 0x5A, charIds[0]=1 (id giocatore+1), un
  PlayerStart in modalità replay, un run WORD terminale da 60 frame senza azioni,
  una camera statica di 60 frame (mode4, keys=NULL, eye=(0,3,-6), target=(0,0,0)).
  Il missionCode corrisponde all'indice predefinito successivo di CFileLoader;
  i dati della missione non sono inclusi.
- La generazione positiva scrive una directory nuova, con manifest SHA256;
  riusa la fixture Init/Logo. Nessuna risorsa commerciale, nessuna musica/registrazione.

## Verifica riproducibile host (GCC, ASan/UBSan)
```sh
python3 ports/xbox360/game_build/generate_boot_title.py --out /tmp/jet2-title-fixture
g++ -std=c++17 -Wall -Wextra -Werror -g -O1 -fsanitize=address,undefined \
  -fno-omit-frame-pointer -Isrc ports/xbox360/game_build/test_title_fixture.cpp -o /tmp/jet2-title-test
ASAN_OPTIONS=detect_leaks=0 /tmp/jet2-title-test /tmp/jet2-title-fixture/fixture
```
Marker ottenuto su sorgenti 7439abeb: `JET2_TITLE_FIXTURE_HOST PASS: five language pairs, seven models, motion, BC1 and demo replay/camera`.
Le verifiche negative troncano DAT/BIN/demo e azzerano il sentinel di fine replay.
Dimensione file aggiunti: 12.492 byte totali per tutte le lingue.
La verifica PPC/Xenia del vero FileManager resta necessaria nell'apposito gate:
`FileCheck`, `FileGet(eFILETYPE_TITLE,0,0,0)` e `FileGet(...,0,1,0)`, reale
CFileLoader fileIndex=1 dopo titolo. Non avanzare artificiosamente il fileIndex.
