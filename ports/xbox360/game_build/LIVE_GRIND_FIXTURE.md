# Fixture preliminare per grind nativo (solo host)

Non attiva un nuovo test guest e non cambia alcuna missione o fixture precedente.
Il checkpoint aggiunge soltanto un rail e le pose artificiali richieste dal metodo
stock `CPlayer::LoadGrindPathStep`, ricavato dal sorgente originale fissato.

- Stage: stesso floor e volumi live, una cella rail 0, tre nodi (1,0.5,0.5),
  (1,0.5,4), (1,0.5,7), normali +Y, flag 0 (rail ordinario). Nessuna
  geometria commerciale. AABB esatta, riferimenti relativi al blocco rail.
- `PlayerTables`: stati stock 0x48/0x4C, righe 30/31, valori artificiali
  distinti per verso e lookahead non nullo. Stato non elencato: default stock.
- `PlayerStatePair` 0x4C (primo grind da `grindComboSide` iniziale 0)
  usa animazioni C1/C2, file E0..E3. Stato 0x48 usa BC/BD, D9..DC.
  Le otto pose sintetiche si aggiungono alle 20 già provate; nessuna animazione
  commerciale recuperata. Il parser verifica scheletro 18, due frame, T/R/S.
- Test host: `copy_stage_bin`, `copy_player_tables`, `animation_sections`,
  `build_motion_copy`; offset corrotto e troncamenti rifiutati. Il test esegue
  il corpo stock di `LoadGrindPathStep` e la tabella stock estratti senza
  riscrittura; classe minima con i soli campi letti/scritti dal metodo.

Esempio (dalla root del repo, `set -e`):

```sh
export PYTHONPATH="$PWD/ports/xbox360/game_build"
w=$(mktemp -d)
python3 -B "$PYTHONPATH/generate_live_grind_fixture.py" --out "$w/gen"
python3 -B "$PYTHONPATH/generate_live_stage.py" --out "$w/old.bin"
python3 -B "$PYTHONPATH/extract_grind_step_source.py" \
 Jet2Decomp/src/JSRF/Player/PlayerStateTables.cpp --out "$w/live_grind_step_source.inc"
g++ -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
 -fno-omit-frame-pointer -Isrc -I"$w" "$PYTHONPATH/test_live_grind_fixture.cpp" -o "$w/test"
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 \
 "$w/test" "$w/gen/stage.bin" "$w/old.bin" "$w/gen/shared.bin"
```

La futura prova guest dovrà osservare input fisico porta 2, neutralità prima
 del rail, transizione stock `FindRailOrGround` → `StartGrind` → `grind(0)`,
 stato movimento 3, camera grind, rail realmente appartenente al `StageBin`,
 progressione di segmento/T, velocità e posizione, contatori grind/score e
 teardown. Non verrà chiamato direttamente `MoveStep` né modificato lo stato
 del giocatore dall'oracolo. L'uscita dal rail e il salto A saranno prove
 successive, non dimostrate da questo checkpoint. HUD: il popup viene richiesto
 normalmente ma la missione sintetica corrente non abilita le parti opzionali.

## Gate guest separato in preparazione

Il percorso lungo (0.5 → 24 → 55) conserva cella 0, posizione X=1, altezza
0.5 e normali +Y, e consente di restare sul rail fino al CMD77 originale.
Il rail corto di verifica host rimane invariato. Motivo: `grind(0)` impone
velocità iniziale 0.9259259 e il `brakeStep` di `g_playerParams` è
0.00046296295; il rail corto causerebbe una caduta prima del WAIT60,
coinvolgendo animazioni di salto non ancora collaudate. Nessun salto o
trick viene richiesto in questo gate.

La variante `generate_boot_title_grind.py` eredita integralmente title live:
96→98 file totali, solo Stage.bin e SSizeCom.bin sostituiti e hash nei due
manifest aggiornati; marker e manifest aggiuntivi. Missione, Yoyo, modelli,
cache e ADX diagnostico silenzioso sono identici a live. Il nuovo osservatore
è condizionato esclusivamente da `JET2_SYNTHETIC_TITLE_GRIND`, usa i 12
frame reali di asse positivo e rilascio, senza scritture allo stato di gioco.
Confronta saturazione iniziale stock, score10, puntatore rail appartenente
alla registrazione originale `StageBin`, interpolazione x/y/z con segmento/T,
progressione e freno fisico stock, `grindRun`/`grindLongest`, posa 0x4C con
step/lookahead materializzati, passaggio al segmento 2, rimozione naturale e
assenza della registrazione rail al ritorno originale. L'oracolo Python
ricontrolla numericamente le stesse misure e confronta log guest e Xenia.

Stato: parser host ASan/UBSan, estrazione stock `LoadGrindPathStep`, sintassi
staged TU e oracolo host verificati; prova guest ancora da eseguire dopo i
regressi del batch precedente. Non dimostra prestazioni o asset commerciali,
né uscita volontaria, salto, trick o rail verticali.
