# Gate successivo: titolo con replay CMD72 (fixture, non ancora Xenia)

Base esatta sorgente pubblico Jet2Decomp `c4180434eeacf7bfb69ad82a97c52793a5bdaa8d`;
Jet2 `6187132938026f94b4b20145405d9263b0c0da6f`. Variante additiva separata
dalla prima demo del titolo. Non cambiare i gate già verdi. Avviare il nuovo
runtime **soltanto** dopo primo gate titolo/demo confermato.

## Dati e dipendenze

`generate_boot_title_replay.py` parte dalla fixture originale della prova
CPlayDemo, conserva i 12 gruppi, cache fredda, cinque logo, title.adx
silenzioso e collisione del pavimento. Sostituisce soltanto i file appena
generati e confronta i byte precedenti prima di farlo; aggiorna hash e size
nei manifest antenati. Aggiunge un ID proprio e cinque nuovi file. Nessuna
musica, asset, modello, texture o animazione del gioco commerciale.

- `Media/Mission/mssn0090.bin`: stage0x10000, tag1; flag0x2A nello slot5
  delle mission flags per evitare ribbon opzionali, come gate CMD73 già
  validato. Resource (OffCnt0x34) count1, record32 byte a0x220:
  `resType=eFILETYPE_PLAYER(2), dwResId=0` (Beat, id originale)
  e condizioni/writes vuoti. `CMission::ReadResourceList/LoadResources`
  usa FileQueue, FileCheck, RegisterResource reali prima di setup2.
- ImmediateCmds OffCnt0x174 count1, Cmd0x54 a0x240: opcode72
  `CMD_SPAWNPLAYER`, args slot0, controller−1, team0, previewList0,
  altre args zero. Nella mode1 del titolo la routine stock ricava
  `KEYRECORD_BASE` dal vero CPlayDemo, imposta PLAYERSTART_BASE,
  CHARID_BASE e controller−1. `CPlayerSlots::Exec0Default` costruisce
  vero CPlayerInput figlio missione e relativo CPlayer figlio input,
  screenIndex4, camera non indicizzata. Non è costruito dall'harness.
- `Media/Title/playdemo00.dat`: 168 byte, record PlayerStart52 byte a52;
  state1, speed0, posizione(1,0,−1), movimento0, stream relativo52.
  Due run InputRecord di quattro WORD LE a104/112: `{8,0,0,0}` e
  `{0x800C,0,0,0}`. Camera statica originale artificiale a120,
  durata60, invariata. Due run intenzionalmente neutri permettono di
  distinguere l'avanzamento del puntatore reale senza pilotare i pad.
  `WideLoadDemoSized` normalizza proprio il range della durata dei run
  allocando insieme PlayerStart+stream nativi. Nessuna scrittura runtime
  sui dati originali artificiali: owner reale del preset resta il titolo.
- `Media/Player/NSizeCom.bin`, `Beat.bin`, `Beat.dat`: gli stessi
  generatori `full_shared/full_character/full_dat` del gate CMD73;
  stats di fantasia, modello pesato triangolo originale inventato,
  scheletro18 e motion T/R/S indici 0x4C,0x55,0x56,0x105. Il caricatore
  `FileManager::getCurrentPlayer` effettivamente cerca il personaggio
  caricato anche da eFILETYPE_PLAYER, recuperando stats, tabelle e motion
  shared. `CPlayer::UseDefaultStats(TRUE)` durante playback usa la tabella
  statica originale g_defaultStats, non stats137 della fixture: non
  assumere la stessa dinamica del gate CMD73. Se un movimento stock
  richiede altre motion, identificarle dall'errore effettivo, senza
  fare una tabella indiscriminata o bypass.
- `Media/Sounds/SE/p_cmn.dat`/`pv_beat.dat`: rispettivamente 36/26
  RIFF mono PCM16 22050 128 frame zero reali, bank10/11 già validati.

## Oracle futuro, solo dopo prima demo

`CPlayDemo::Exec0Default`: il manager mantiene titolo e preset, carica
missione, chiede musica, attende state2 e chiama setupMssnFromBin originale.
Il gate distinto osserverà ogni tick reale RunFrame, senza impostare
nextSwitcherFunction, record o input state. Quando nasce player verificare:

1. Registro resource type2/id0, FileCheck, FileGet stats/tabelle/modelli,
   bank10/11 reali. Missione setup3 e `nextImmediateCmdIndex==1`.
2. `CPlayerSlots::stateIDs[0] == eACTID_PLAYERINPUT_MIN`; `input->m_lpParent`
   reale missione, `GetAction(input->childActID)` vero CPlayer figlio.
   `slots->arr[0].controller==-1`, screen4, charId0, input controllerIndex0,
   record pointer all'inizio pari a `reinterpret_cast<InputRecord*>(preset->inputRecord)`.
3. `CPlayerInput::Exec0Default` legge il primo run, `recordFramesLeft`
   scende, `record` avanza esattamente di un InputRecord al secondo;
   `record->frames` passa 8→0x800C, durata12, `lastInput`/stick/buttons neutri.
   Alla fine in mode1 `state==6` (no delete precoce), input e player
   ancora presenti. Il `playerMember` copiato in CPlayerSlots viene
   riscritto a state0/inputRecordNULL da Exec: non pretendere che
   mantenga state1 dopo tick. La sorgente preset rimane invece di proprietà
   titolo. `stats` passa a g_defaultStats durante replay, non forzarlo.
4. Naturale timer60→0, teardown mission/input/player/camera/titolo,
   nessun consumo di risorse dopo owner morto, resource manager drena
   e bank/player file rilasciati. Conservare tutti i controlli reali
   dell'oracle title demo originale (audio, camera, lifecycle). Marker
   nuovi separati, non dichiarare successo solo per presenza fixture.

## Host evidence

```
python3 ports/xbox360/game_build/generate_boot_title_replay.py --out /tmp/jet2-replay
g++ -std=c++17 -O1 -g -Wall -Wextra -Werror -fsanitize=address,undefined \
  -fno-omit-frame-pointer -Isrc ports/xbox360/game_build/test_title_replay_fixture.cpp -o /tmp/replay-test
ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1 /tmp/replay-test /tmp/jet2-replay/fixture
```

Verificati realmente `JET2_TITLE_REPLAY_FIXTURE_HOST PASS`,
`JET2_TITLE_FULL_PRELOAD_FIXTURE_HOST PASS`, `JET2_STAGE_FLOOR_FIXTURE_HOST PASS`;
questi ultimi due riusando test esistenti, sulla nuova fixture.
Il parser test usa decoder effettivamente chiamati dal wide loader,
normalizza missione e stream WORD, rifiuta troncamenti, campi overlapping,
resource type errato, run nullo o senza bit terminale. Verifica player
stats/motion records e quattro modelli/due texture/quattro key lists,
62 bank RIFF con campioni zero. Totale delta file 67805 byte, solo
asset sintetici e diagnostici. Questo **non** è un test CPlayerInput in
esecuzione o una conferma di gameplay: rimane il gate guest separato.

## Gate host/guest integration batch44

Base integrata `c7e98aea59216792537feebc6c800dd274aa1d90`, tree
`13f476761b80f4d9660bc6ac5aa66a003bed0fae`. Dopo batch44, il gate title demo
originale ha già verificato CPlayDemo, setup3, silenzio ADX, camera, titolo e
lifecycle in Xenia. Si riusa integralmente il suo helper e si aggiunge una
sola macro `JET2_SYNTHETIC_TITLE_REPLAY` (oltre alle tre macro title-demo).
Il nuovo `title_replay_oracle.hpp` verifica registrazione reale a setup2,
Resource/Cmd native relocation, reale slot/input/player e g_defaultStats,
input record first/second run transitions con contatori 8..1,12..1, state6,
progressione frameCounter e pose finite, rimozione naturale degli attori e
curve, FileManager/SoundManager/key texture release. Nessuna iniezione.
Il controllo pose si applica al primo frame del vero player; la fase
costruttore può precedere tale frame. Dopo state6 si verifica il ritorno
naturale alle stats del personaggio (switch default del reader).

Marker guest (ancora da verificare):

- `JET2_TITLE_REPLAY RESOURCES: native PLAYER resource, 18-bone models and active silent banks`
- `JET2_TITLE_REPLAY ACTOR: original CMD72 slot0 controller=-1 screen4, real CPlayerInput/CPlayer`
- `JET2_TITLE_REPLAY RUN0: native preset record[0], frames=8, default stats`
- `JET2_TITLE_REPLAY RUN1: native record pointer +1, frames=12`
- `JET2_TITLE_REPLAY TERMINAL: state1->6 after exact 8+12 native input ticks`
- `JET2_TITLE_REPLAY ACTOR_RETIRED: original input/player removed, curves released`
- `JET2_TITLE_REPLAY RELEASE: original player resources, banks and texture keys released`
- `JET2_TITLE_REPLAY PASS: actual player replay, title lifecycle and clean shutdown`

Più tutti i marker precedenti del gate demo e handoff. Verificata vera
preparazione sorgenti target (`prepare_game.py --native-endian --native-renderer`)
con pin esatti e compilazione sintattica GCC C++17 di synthetic_logo_frame.cpp
nella nuova macro. Tutte le cinque modalità precedenti (base, midfade,
cold, handoff, demo) hanno output preprocessato byte-identico. Il vecchio
helper no-spawn rimane attivo quando la macro replay non è definita.
