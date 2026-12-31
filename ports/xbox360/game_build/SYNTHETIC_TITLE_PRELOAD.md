# Precaricamento titolo: missione 0090, Misc, StageObj11

Estensione additiva alla fixture Title: il loader originale CFileLoader sceglie
12 coppie tipo/id nella tabella in CFileLoader.cpp. Questo gate arriva al
passaggio successivo all'indice4, non esegue il gioco, non salta logo o fade.

| Index | FileCheck type/id | Percorso esatto o prossimo requisito |
|---|---|---|
|0|TITLE 0|Title[EFGS].dat/bin e playdemo00.dat (fixture precedente)|
|1|MISSIONBIN 0x5A|D:/Media/Mission/mssn0090.bin, stageId1, totalTags1|
|2|MISSIONDAT 0x5A|D:/Media/Mission/mssn0090.dat, record0 e sentinel, reale mesh FVF0x1206|
|3|MISC 0|D:/Media/Misc/Misc.bin/dat, slot texture2 key D1000016|
|4|STAGEOBJ 1|D:/Media/StgObj/StgObj11.bin/dat, una mesh, motion, part-key D1000017|
|5|EFFECT 1|ptcl_ply BIN/DAT (37 record), ptcl01 BIN/DAT (12 record plus 2 stage texture); sound bank52 se_stg01.dat, 41 records|
|6|PEOPLE 0|People01.dat/bin, sound bank50 se_pple.dat, 31 records|
|7|CAROBJ 1|CarObj01.bin/dat, sette gruppi BIN e quattro DAT|
|8|STAGE1 0x10000|stage1, registrazione classi/stage group0|
|9|STAGE2 0x10000|stage1, stage group completamento|
|10|MARKPRESSORTEX 0|g_chapterPressFileNames / g_chapterPressXlFileNames; capitolo0 PRESS/JSRF_TEXS_0.JTX / JSRF_TEXSx0.JTX (verificare selezione save)|
|11|MARKDEFAULT 0|Z:/Media/Mark/DEFAULT/JSRF_TEXS0/1.JTX (cache; 2 BC2 1024²)|

Il gate PP/Xenia deve verificare reali FileCheck per gli indici1..4,
FileGet MISSIONBIN(0x5A,0,0) stageId1 / totalTags1, FileGet MISSIONDAT(0x5A,0,0)
e (0x5A,1,0) non nulli, Misc texture2, StageObj fileNumber1 texture0
key D1000017 e CModel/Motion alla chiave modello0x400. Gli slot assenti
sono liste vuote dichiarate, non copie di asset. Gli effetti, People e altri
dati successivi non sono ancora generati in questa estensione: non dichiarare
loader completo, gameplay o title.

CLogoScreen::Exec0Default avanza in modo naturale: fade->sostenuto >120 frame,
legal >720 frame, poi fade fino allo stato15 che richiede cancellazione attore.
La cache builder si attiva quando il FileLoader non esiste più. Non iniettare
skip né cambiare fileIndex. Per il gate corto basta fermarsi prima dell'effetto
e disporre dei record caricati; per l'intera sequenza serviranno anche indici5..11.

Test host effettivo con decoder MissionBin/Dat, MiscBin/Dat, Objects, Motion:
```sh
python3 ports/xbox360/game_build/generate_boot_title_preload.py --out /tmp/jet2-preload
g++ -std=c++17 -Wall -Wextra -Werror -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -Isrc ports/xbox360/game_build/test_title_preload_fixture.cpp -o /tmp/jet2-preload-test
ASAN_OPTIONS=detect_leaks=0 /tmp/jet2-preload-test /tmp/jet2-preload/fixture
```
Marker ottenuto: `JET2_TITLE_PRELOAD_FIXTURE_HOST PASS: mission0090, misc, StgObj11 model/motion/texture`.
Troncamenti rifiutati dai decoder. Incremento: 1.990 byte. Nessun dato commerciale;
il vero caricamento tramite FileManager e CFileLoader attende gate PPC/Xenia.
