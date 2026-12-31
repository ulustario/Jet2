# Seconda estensione preload: Effect, People, CarObj

Fixture additiva a Title Preload; copre CFileLoader indici5..7 senza attivare
alcun attore di gioco. Le tabelle originali EffectTables.cpp contengono
37 record per id6 e 12 per id1 (sentinel -1, non 38 e 14). Ogni record sintetico
ha un ParticleParams di tipo point sprite, direzione +Y, life30, size 0.25, una
texture BC1 artificiale, indice mesh=FFFFFFFF e due liste BIN vuote.
Il parser originale prevede fisici descrittori inline, non la tabella di
offset separata usata dal resto di FileSection. Per id1 sono aggiunte due
texture stage al prefisso. Non sono i parametri, modelli o effetti del gioco.
People contiene un triangolo, due motion da 2 frame e una lista key texture.
CarObj contiene due triangoli indipendenti (due gruppi modello), due liste
texture, una pista artificiale con due punti, distanze 0 e 10, nessun altro dato.
La banca SE52 usa g_bankRecords51[41] e SE50 g_bankRecords50[31]:
i file sono PCM16 mono 22050 Hz totalmente silenziosi, 128 campioni ciascuno.

Test originale decoder host (GCC, Werror, ASan/UBSan):
```sh
python3 ports/xbox360/game_build/generate_boot_title_preload_actors.py --out /tmp/jet2-actors
g++ -std=c++17 -Wall -Wextra -Werror -g -O1 -fsanitize=address,undefined -fno-omit-frame-pointer -Isrc ports/xbox360/game_build/test_title_preload_actors_fixture.cpp -o /tmp/jet2-actors-test
ASAN_OPTIONS=detect_leaks=0 /tmp/jet2-actors-test /tmp/jet2-actors/fixture
```
Marker ottenuto `JET2_TITLE_PRELOAD_ACTORS_FIXTURE_HOST PASS: effect6/1, silent SE52/50, People01 and CarObj01`.
Incremento 117425 byte. La validazione reale richiede FileCheck(EFFECT,1), (PEOPLE,0),
(CAROBJ,1) e FileGet: effetto 1/6 record0 non nulli, life30 e texture reale; People
present e model/variant/shared motion 1; CarObj track/model1/model2 non nulli
alle chiavi id1*0x400. Il banco audio deve essere verificato dopo il drain: checkEffect
risulta loaded prima che la readEffect completi la banca 52. Nessun caricamento
della musica o effetto riprodotto; la fixture host non dimostra l'effettivo
FileManager né il gioco avviabile.
