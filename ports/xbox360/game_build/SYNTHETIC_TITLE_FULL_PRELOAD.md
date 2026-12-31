# Preload completo: input Stage 0x10000 e Mark

Questa fixture finale è una variante distinta: compone Title, Preload e Preload Actors,
aggiunge file per gli indici8..11 della tabella CFileLoader e modifica esclusivamente
il BIN sintetico mssn0090 appena generato, da stageId1 a 0x10000. Tale stage ID corrisponde
alla tabella CFileLoader e alla formula di `FileManager::makeStagePath`: major=1
minor=0 quindi Stg10_. Le due liste di modelli sono distinte e hanno start0=0,
start1=1, start2=2. Il modello 0 deve risultare residente dopo STAGE1 e il modello1
dopo STAGE2. Sono gli stessi formati sintetici già usati nei gate missione,
non geometrie del gioco.

MarkPressOrTex id0 legge il returnChapterNo iniziale (0 nella fresh SaveData,
`SaveData.cpp` Reset). I due file sorgente PRESS/JSRF_TEXS_0.JTX e
PRESS/JSRF_TEXSx0.JTX sono ciascuno 1 MiB di blocchi BC2 artificiali
(1024x1024, alfa piena, colori rosso/verde). Il vero `WriteTagTexture`
deve copiarli in Z:/Media/Mark/DEFAULT/JSRF_TEXS0/1.JTX (cache).
La directory cache esiste nella fixture grazie a un marker non-JTX,
ma entrambe le destinazioni JTX sono *inesistenti* inizialmente.
Non precompilare la cache per nascondere un errore di scrittura.
MarkDefault deve caricare i due fixed key 0x102,0x103, entrambi 1024².
Verificare il flag eGLOBAL_MARKDEFAULTLOADED e, tanto importante,
che i byte dei due output siano esattamente i rispettivi input; nessun fallback
TagImage.done può essere considerato sufficiente.

## Test host
```sh
python3 ports/xbox360/game_build/generate_boot_title_full_preload.py --out /tmp/jet2-full-preload
g++ -std=c++17 -Wall -Wextra -Werror -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -Isrc ports/xbox360/game_build/test_title_full_preload_fixture.cpp -o /tmp/jet2-full-preload-test
ASAN_OPTIONS=detect_leaks=0 /tmp/jet2-full-preload-test /tmp/jet2-full-preload/fixture
```
Marker ottenuto `JET2_TITLE_FULL_PRELOAD_FIXTURE_HOST PASS: mission stage0x10000, Stg10 model sets and PRESS BC2, cache initially empty`.
Incremento 2107648 byte, quasi completamente dovuto ai due atlas artificiali.
La fixture corta e i gate precedenti restano identici. Per testare il BIN missione
della variante completa non usare l'oracle stageId1 della fixture corta.

Il gate guest futuro deve osservare i 12 veri FileCheck, i record FileGet,
e la reale distruzione attore CFileLoader. Il logo non va skippato:
`CLogoScreen::Exec0Default` esegue tutti i fade/stati e, a fileLoader concluso,
attiva cacheBuilder; la sua terminazione e la conseguente transizione
WaitDestructLogos->FreeLogos->PrepareTitle devono essere osservate senza iniezione.
Questo test host non prova né la conclusione della cache builder, né CPlayDemo,
né un titolo giocabile. Non contiene musica, registrazioni o asset commerciali.
