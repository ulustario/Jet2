# Prossimo ingresso titolo originale: CPlayDemo, missione 0x5A, camera

Fixture additiva **da usare dopo** i gate preload e logo/cache naturali. Dipende da
`generate_boot_logo_frame.py` con full_cache=True, che include le nove tabelle cold-cache
e il preload completo. La variante usa gli stessi input logo artificiali e marker del gate handoff. Non anticipare l'integrazione prima della
prova guest di tali gate.

## Percorso originale verificato nel sorgente
1. CLogoScreen scompare normalmente → CActSequence::WaitDestructLogos → FreeLogos
   → PrepareTitle. PrepareTitle imposta globale 0xB=1 e crea CMissionManager,
   che sceglie execSwitchValue=0x12. Le due funzioni queueTitleFile/startTitleDemo
   (0x12→0x13→0x14) effettuano la verifica esatta FileCheck(TITLE,0), poi
   `new CPlayDemo(manager,eACTID_PLAYDEMO,...)`. QueueFile originale ritorna TRUE
   quando il loader è idle anche se un initializer rifiuta il file già residente;
   non c'è bisogno di iniettare un secondo caricamento.
2. CPlayDemo ctor ottiene LoadedDemo reale, charIds[0]-1=0, capitolo0 e digits90
   da missionCode0x5A, chiama MissionCreate. CMission attraversa gli stati0..0xD:
   mission BIN/DAT0x5A, mark, resource list, Stage1/2 0x10000 già residenti.
   `WaitStage2` imposta setupProgress2; 0xD è il Nop originale, non un blocco
   da accorciare. Il gate deve vedere la missione a setup2 senza iniezione.
3. CPlayDemo::Exec0Default, mentre waiting/loading, osserva IsMissionLoaded
   (setupProgress>=2) e chiama setMusic(0,0). Il mapping reale della musica id0
   è D:/Media/Z_ADX/BGM/title.adx. In questa fixture il file ha **solo
   silenzio diagnostico**, 48000 Hz stereo, 60 s, ADX v3, tutti frame zero.
   Nessun brano, registrazione, hook o note riprodotti. 
   CTrtADXStreamManagerXbox::UpdateStreamStates transita a musicState2 quando
   ADXT_GetNumSmplObuf(handle,0)>=0x2000 e ADXT_GetStat non è 0 o5.
   Non assegnare musicState, non sostituire ADXT, non iniettare waiting=false.
   Il gate deve osservare buffering reale e avanzamento campioni, come da
   precedente probe audio (8192 campioni su Xenia).
4. Il tick seguente a waiting=false usa la prima entry, imposta globali dei
   record 0x14D..0x150, timer60, chiama setupMssnFromBin(FALSE). Tale funzione
   entra nella vera setupFromBin a setupProgress2, porta a 3/stato0xE,
   crea CStageObjectManager e CStage e azzera il timer missione.
   CPlayDemo crea davvero CDemoCamera e CTitleScreenHost; il costruttore
   di quest'ultimo crea CTitleScreen, che lega direttamente models/motions
   ai puntatori TitleFile nativi. La fixture usa una camera mode4 statica,
   ready dopo Exec0Default, eye=(0,3,-6), target=(0,0,0).
   Il BIN Stg10_ viene sostituito soltanto nella copia appena generata
   con il pavimento e volume artificiali del gate StageFloor (stessi
   due model set). Nessuna ricostruzione delle geometrie del gioco.

## Oracle e teardown del nuovo gate
Verificare sequence WaitEndTitle, manager reale/titleFileLoaded e switch0x14,
CPlayDemo->file e missionId0x5A, setupProgress2 osservato, musicState2
ottenuto realmente, poi index1/first=FALSE/timer vicino 60,
setupProgress3, CStage con StageBin 0x10000 e camera ready/pose,
CTitleScreenHost/CTitleScreen con parent exact e models/motions nativi.
Nessun claim gameplay o title menu completo; questa fixture non spawna un
player. La scena dura 60 frame, sufficienti alla prova della prima entry,
non alla pressione Start/Menu (WaitOneSecond è 60 frame e la demo può
terminare prima del menu). Il silenzio diagnostico finito da 60 s è dimensionato per il mixer reale
anche con WARP lento. B53 titlevisual: 150 hitch (10184,6 ms) da ADX READY
fino a FAIL80 dopo entrambe le catture PPM corrette; la vecchia fixture
10 s raggiungeva EOF prima del teardown originale. Nessun loop infinito;
restano obbligatori ADX live, progresso e stop originale.

Per teardown: la demo breve può scadere naturalmente (timer→0 cancella
missione/camera, poi demo e manager); non usare skip e non far avanzare
artificialmente la sequenza. In modalità titolo (global0xB=1) CMission::~
**non** libera i resource nodes mission/stage; il manager libera il titolo
quando titleFileLoaded=1. Non chiamare FileFree mentre attori possiedono
modelli. Dopo manager/mission/host scomparsi, liberare i nodi attraverso
g_ResourceManager.FreeAllResources() prima dei preload residui (FileCheck,
FileFree inverso), o usare l'esatto shutdown del runtime già verificato.
Nessuna doppia free TITLE. Fermarsi prima del ciclo titolo successivo.

## Dopo questo gate: replay giocatore (separato)
CMD_SPAWNPLAYER **72** slot0 in modalità1 usa charId globale P1 e il
PlayerStart da eGLOBAL_KEYRECORD_BASE; CMD73 usato dalla prova player
slot4 è una strada diversa. Per farlo riprodurre servirà la risorsa reale
PLAYER(2), id0 nel vettore Resource (record32 byte, offset/count a 0x34,
conditions e writes vuoti) acquisita da CMission::ReadResourceList/LoadResources
prima di setup2, con NSizeCom.bin, Beat.bin/dat e i bank10/11 diagnostici
già convalidati dal gate player. GetCurrentPlayer cerca anche il personaggio
caricato via normale eFILETYPE_PLAYER e corrispondenza low-byte. Solo allora
aggiungere comando immediato CMD72 slot0 con zero preview list e preset reale;
nessuna iniezione di CPlayer o stato/input. Una durata distinta più lunga
servirà per testare movimento e menu. Non implementata in questa fixture:
va verificata dopo successo del primo ingresso.

## Verifiche host ottenute
```sh
python3 ports/xbox360/game_build/generate_boot_title_demo_entry.py --out /tmp/jet2-title-demo
```
Marker già ottenuti da test_stage_floor_fixture.cpp (Stg10_.bin) e
test_title_full_preload_fixture.cpp su tutto il bundle, GCC ASan/UBSan-Werror:
- JET2_STAGE_FLOOR_FIXTURE_HOST PASS
- JET2_TITLE_FULL_PRELOAD_FIXTURE_HOST PASS

Il nuovo test C legge il file ADX generato e usa realmente ADX_ScanInfoCode,
ADX_DecodeInfo, ADX_GetCoefficient, ADX_DecodeMono3 su tutti i frame/channels
e ADX_DecodeFooter. Materializzare i due file del codec e gli header con la
trasformazione `ports/xbox360/game_build/audio_prepare.py` (transform
adx_dcd.c/adx_adpcm.c, native_ext(cri_ext.h), ENDIAN→cri_be.h, cri.h originale).
Con GCC `-std=c99 -O1 -g -Wall -Wextra -Werror -Wno-unknown-pragmas -fno-builtin
-fsanitize=address,undefined -fno-omit-frame-pointer -ffunction-sections
-fdata-sections -I<staged>`, aggiungere `-Wl,--gc-sections -lm`. 
`ASAN_OPTIONS=detect_leaks=0 UBSAN_OPTIONS=halt_on_error=1`.
Risultato reale:
`JET2_TITLE_DEMO_ADX_FIXTURE_HOST PASS: actual ADX decode 2880000 x2 silent samples, 48k stereo, EOF` con `-DJET2_ADX_SILENCE_SAMPLES=2880000`.
Sul raw originale non materializzato UBSan rileva signed-shift nella lettura
footer; la trasformazione endian esistente risolve il difetto. Non modificato
il codec per questo test. Il bundle aggiunge 3240103 byte, quasi interamente
silenzio diagnostico; nessun asset musicale/commerciale.
PPC/Xenia e il vero stream/sequence CPlayDemo sono ancora da verificare.

## Integrazione guest indipendente
Il nuovo header `title_demo_entry_oracle.hpp` espone `title_demo_entry_fixture_ready()`
e `check_title_demo_entry(seq,manager)`. Il gate originale di handoff del logo
chiama il primo prima di creare il runtime e il secondo al primo vero
CMissionManager con execSwitchValue 0x12/0x13. Definizioni insieme:
JET2_LOGO_SUSTAINED_COLD_CACHE, JET2_LOGO_TITLE_HANDOFF e
JET2_SYNTHETIC_TITLE_DEMO_ENTRY. Nessuna modifica alle varianti precedenti;
l'helper usa RunFrame originale e verifica HostTicks/m_dwFrameCount.
Il readTitle residente torna TRUE in case0 prima di BeginRead, perciò l'oracle
confronta gli stessi puntatori modello/motion/demo nel vero manager;
nessun blocco o riavvio artificiale della lettura.

Marker guest attesi (non ancora confermati):
- JET2_SYNTHETIC_TITLE_DEMO_ENTRY DEMO: real CPlayDemo, resident title retained
- JET2_SYNTHETIC_TITLE_DEMO_ENTRY SETUP2: mission 0x5A and stage 0x10000, wait original music
- JET2_SYNTHETIC_TITLE_DEMO_ENTRY ADX REQUEST: original setMusic(0,0)
- JET2_SYNTHETIC_TITLE_DEMO_ENTRY ADX READY: state2 stat=... buffered=...
- JET2_SYNTHETIC_TITLE_DEMO_ENTRY ACTORS: setup3, real CDemoCamera and CTitleScreenHost/CTitleScreen
- JET2_SYNTHETIC_TITLE_DEMO_ENTRY CAMERA: real static pose, CStage motion tick
- JET2_SYNTHETIC_TITLE_DEMO_ENTRY RETIRED: timer zero, original title/mission/camera/manager destructors, ADX stopped
- JET2_SYNTHETIC_TITLE_DEMO_ENTRY RELEASE: original resource manager drained; residual preloads remain with caller

L'helper ritorna 0 solo dopo questi controlli e almeno due osservazioni con count
ADX crescente, rate48000 e sample positivi. Il caller verifica il proprio shutdown
e libera preload residui dopo owner morti. In errore con attori ancora vivi
non liberare modelli da sotto gli owner: percorso destructor nativo, uscita nonzero.
Il test host è sintattico con sorgenti pubblici esatti c4180434/bf60589d;
il coordinatore handoff ha verificato anche le macro combinate. Marker host
JET2_TITLE_DEMO_ENTRY_HOST_SYNTAX_PASS.
