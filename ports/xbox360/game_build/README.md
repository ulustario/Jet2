# Target di unità di gioco native PPC32

Non è il renderer né il port giocabile. Compila undici unità **originali**: FRNG, KeyNames, HudLayout,
CharacterSoundTables, GraphSearch, cinque gestori di regioni e ScoreLabels.
Le unità vivono nella libreria statica jet2_game_core; il test XEX è un
consumatore di quella libreria, non una seconda implementazione del gioco.

## Preparazione e test
```sh
git submodule update --init --recursive
python3 -B ports/xbox360/game_build/test_inventory.py
python3 -B ports/xbox360/game_build/prepare_game.py --output build/xbox360-game
cmake -S ports/xbox360/game_build -B build/xbox360-game-ppc -G Ninja \
  -DJET2_PREPARED="$PWD/build/xbox360-game" \
  -DCMAKE_TOOLCHAIN_FILE="$XSDK/cmake/xsdk.cmake" -DXSDK_TOOLCHAIN="$XSDK_TOOLCHAIN"
cmake --build build/xbox360-game-ppc
```

Eseguire jet2_360_game_core_test.xex con il job Xenia già validato e
verificare i tre marker JET2_GAME_CORE PASS, JET2_GAME_LOGIC PASS e JET2_GAME_REGIONS PASS,
oltre all'uscita con codice zero. Il test usa il generatore originale,
le tabelle del gioco e l'algoritmo originale di ricerca della strada in
GraphSearch: due archi, costo di percorso, confini delle regioni e percorso
non raggiungibile. Le verifiche ABI PPC sono static_assert. Non ci sono file
di musica o altri asset di gioco.

Il caso GraphSearch con matrice non è ancora verificato: i quattro simboli
di MMatrix sono fixture del test che terminano se invocati, e soltanto il
test fornisce scratchpad e vDistSquared. Il target statico del gioco lascia
quelle dipendenze aperte e dovrà collegare le implementazioni del port
matematico e SaveData. Non usare le fixture nel futuro eseguibile gioco.

Per test host senza xsdk: configurare una directory distinta con
-DJET2_CORE_HOST=ON e -DJET2_PREPARED=..., compilare e usare ctest.
Compilazione oggetto con G++ C++17, archivio statico di undici unità, link e
runtime host confermati. CMake non era disponibile nell'ambiente locale;
la configurazione PPC/Xenia richiede verifica sul runner.

## Selezione
Il preparatore riprende la precedenza src/ sopra Jet2Decomp/src e le quattro
famiglie di build.py (JSRF, MUSASHI, CRI, XDK/Uuid), ma copia i sorgenti
testuali **senza applicare i rewrite desktop x64**. Il manifest deterministico
con digest per file distingue origine, unità ammesse, unità da riesaminare,
file di supporto e indicatori lessicali di rischio (non una prova di
compatibilità). Gli overlay sono candidati, non una certificazione che
funzionino su 360. L'inventario non comprende risorse binarie.

Il desktop usa x64_rewrite, ptr32_members, OUTP/PPCAST, sostituzioni di asm,
widening, header XTL fittizi, e un ABI LLP64 simulato. Non riusare l'intera
pipeline su PowerPC 32: parte dai layout originali, preserva i size check
verificabili e adotta singolarmente le sostituzioni x86/portabilità di x64.
Il piccolo xtl.h in include/ è *solo* per il gruppo iniziale, non va usato
come SDK generale; aggiungere altri gruppi con compatibilità esplicita.
Le virtual_aliases desktop che mappano JSRF/aliases.asm devono essere
adattate alla nuova ABI e verificate al link (non sono comprese nel core).

## Metodo dai port esistenti

- [ioQuake360](https://github.com/Mayo1970/ioQuake360): build con xsdk GCC,
  renderer null come primo obiettivo, moduli nativi statici, Xenia headless,
  renderer Vulkan separato e compilazione shader offline. Applicare questo
  metodo a Jet2, non importare il codice Quake.
- [Dusklight Xenon](https://github.com/xenosworks/dusklight-xenon/blob/xenon/docs/README-xsdk.md):
  target CMake xsdk separato, modifiche sotto guardie __XSDK__, SDL-xenon,
  aurora-xenon e Vulkan4Xenon. Asset esterni, pool dimensionati alla RAM
  condivisa, opzione per registrare GLSL con un renderer null. Per Jet2
  seguire lo stesso principio: backend dedicato, logica comune, shader
  offline, lettori LE espliciti (a differenza del disco GameCube BE).

## Espansione
1. Far passare le undici unità su xsdk, link e Xenia.
2. Integrare MMatrix, MMath e scratchpad reale: GraphSearch.cpp include
   direttamente SaveData.hpp e MMatrix.hpp, che ora compilano senza
   estese API XTL; le implementazioni restano da collegare.
3. Estrarre dal manifest le unità game logic prive di dipendenze grafiche;
   aggiungere gruppi CMake espliciti e diagnostiche macchina per unità,
   con errori di include, ABI e linker classificati separatamente.
4. Adottare patch portabili e lettori endian-target già isolati,
   senza applicare in blocco i cambiamenti per puntatori x64.
5. Link completo con backend null e caricamento dati, poi Xenos/Vulkan 1.0,
   input/audio reali e shader offline; collaudo su Xenia e su console.

I target desktop restano intatti.

## Batch logica: regioni, missioni, file, animazione e movimento

```sh
python3 -B ports/xbox360/game_build/audit_batch.py \
  --prepared build/xbox360-game --compiler g++ --jobs 4 --output batch-host.json
# Ripetere sul compilatore xsdk installato, aggiungendo i flag del toolchain:
python3 -B ports/xbox360/game_build/audit_batch.py \
  --prepared build/xbox360-game --compiler "$XSDK_TOOLCHAIN/bin/powerpc-xsdk-elf-g++" \
  --output batch-ppc.json
```

Il report compila oggetti veri indipendentemente, non si limita a cercare
stringhe; l'output è JSON per unità, con diagnostiche del compilatore.
Il programma restituisce 2 se una unità ammessa non compila; con
--fail-on-blocked restituisce errore per tutti i candidati bloccati.
Non confonde le unità ammesse con quelle collegabili al gioco completo.
Gli oggetti temporanei dell'audit vengono rimossi automaticamente.
Il manifest produce anche core_sources.cmake, unica fonte della lista CMake.

Risultato host su checkout locale precedente al checkpoint:
25 unità candidate, 7 oggetti riusciti, 18 bloccati. Sei nuovi oggetti
ammessi (cinque gestori regioni più ScoreLabels), MatrixAngles è compilabile
ma rimane separato per l'integrazione con MMath/MMatrix.
11 oggetti totali composti in archivio statico, link dei test e tre marker
di successo. I test delle regioni esercitano inserimento/rimozione e hit
di Box, progresso di una Challenge e attivazione del nome dell'uscita.
La fixture IsInVolume è limitata al test e non sostituisce GameHelpers.
PlaneRegionManager e CSysRouteSectionManager compilano, ma non sono
ancora testati a runtime: richiedono funzioni reali di CollisionPlane.
Il link tramite ar/G++ è stato provato; CMake non era installato.

Dal report batch_host_report.json:
- 16 candidati bloccati inizialmente dal tipo LARGE_INTEGER in Action.hpp,
  molti poi dallo stesso IID/COM e dai tipi D3D. Conviene un gruppo ABI
  XTL comune, controllato e condiviso, non 16 modifiche identiche dei file.
- TrickName richiede xgraphics.h del percorso grafico.
- InputStateTables usa __cdecl prima dell'inclusione di xtl.h e richiede
  il layer COM/DirectInput; non conviene fingere che sia portabile.
- Le cinque unità regioni dipendono da IsInVolume e, per piano/route,
  MakeSegment, MakeTriangle, IsInTriangle, IsPointBetween,
  IntersectLinePlane e vDot. Sono confini precisi di integrazione motore.

## ABI comune e secondo passaggio batch

Il gruppo non ha più un xtl.h limitato a FRNG: il nuovo xtl_abi.hpp
dichiara tipi numerici, interi a 64 bit con LowPart/HighPart nell'ordine
nativo, GUID/IID e IUnknown/IClassFactory. I GUID standard sono definiti
in guid.cpp con i valori delle unità originali XDK/Uuid e ampiezza
garantita anche su host LP64. Questo non significa compatibilità binaria
con vtable MSVC: i componenti del port devono condividere l'ABI GCC
nativo. Il test ABI esercita anche QueryInterface/AddRef/Release con un
oggetto C++ nativo di prova.

Le dichiarazioni D3D8, DSound e xgraphics vengono copiate esattamente dalle
intestazioni legacy già presenti in Jet2 (digest nel manifest) e non
introducono implementazioni GPU o audio. I simboli operativi memoria sono
KernelVirtualAlloc/Free come nel backend nativo del port; le altre API
sono soltanto dichiarate e devono essere collegate ai rispettivi backend.
Nessun servizio fittizio di successo. I metodi inline non usati negli
header legacy sono eliminati mediante sezioni per funzione e GC al link.

Nuovo risultato host: 19/25 oggetti del batch, 6 bloccati, **18 unità
originali ammesse** e un supporto GUID; archivio di 19 oggetti,
link ed esecuzione dei quattro marker PASS inclusa la nuova prova
JET2_XTL_ABI PASS: integers, GUID, COM. Le sette unità aggiunte sono
CFileLoader, ProgressFileLoaders, AnimationMachine, MissionMap,
MissionPlayerState, RacePathManager e PlayerParams. Compilazione
oggetto verificata, non avvio o comportamento completo delle nuove
unità: richiedono ancora i servizi veri e la chiusura del grafo di link.
Cinque overlay compilano ma rimangono in audit (SaveData, CLastStage,
MissionMachine, NoiseTankGroup, TrickName); MatrixAngles è del gruppo
matematico. Il report per tutte le unità è batch_abi_host_report.json.

Blocchi rimanenti: FileTypeReaders e MissionClock convertono puntatori
in UINT (diagnostica host LP64, da verificare su PPC32); GameHelpers
definisce operator new(unsigned int) invece di size_t (non introdurre
un secondo allocatore prima della chiusura del servizio memoria);
KeyframeAnimation e HalfpipeSkateState dichiarano fmin/fmax/rint in
conflitto con la libreria C++ (coordinare con il nuovo modulo MMath);
InputStateTables usa interlocked (backend atomiche/thread).
Rimane necessario il gate PowerPC/Xenia con macro JET2_XBOX360_TARGET.

## Staging matematico e batch da cinquanta unità

Lo staging ora riutilizza le sostituzioni asm originali di build.py
soltanto nelle unità autorizzate da native32_math.py, senza importare
wide.py o modificare i target desktop. Il manifest conserva sha256 del
sorgente originale e di quello preparato e indica le modifiche.
In GameHelpers si rimuovono soltanto le definizioni globali new/delete:
il CRT nativo resta proprietario dell'allocatore generale. In
KeyframeAnimation la dichiarazione di new diventa <new>. Le tre funzioni
fmin/fmax/rint del gioco sono rinominate coerentemente con il port desktop,
dopo l'inclusione di math.h. Gli intrinsics Interlocked usano GCC nativo.
Il logging Xenia viene emesso da native_log.cpp, che non include XTL
perché HANDLE dell'SDK nativo ha tipo diverso da quello Win32.

Nuovo audit di 50 unità (azioni, file manager, menu di avvio, player):
39 oggetti compilati, 11 bloccati. 31 unità reali ammesse nell'archivio
statico + GUID e quattro marker runtime host riusciti. InputStateTables
ha compilato nello stesso audit ed è aggiunto come 32esima unità.
Per le nuove unità è confermata compilazione oggetto; il link completo
del gioco e i servizi operativi non sono ancora verificati.
Report batch_50_host_report.json.

Il gruppo math e le fixture GraphSearch/regioni devono ancora essere
integrati con le implementazioni del port matematico e memoria reale;
nessuna fixture è inserita nella libreria di gioco.
I cast di puntatore a UINT/int nel lettore/relocatore e nei texture
handle sono validi solo nell'ABI 32 bit e richiedono test PPC32; non
mascherarli con cast troncanti per far passare il compilatore host.
Gli header aggiungono dichiarazioni dei servizi file/input e diagnostica
HostScreen, ma non le implementazioni. Il bootstrap ActMan e TitleScreen
richiede il completamento dei loro grafi di simboli.

Audit scalabile dei gruppi non ancora affrontati (nessuna duplicazione
dei cinquanta già analizzati):
```sh
python3 -B ports/xbox360/game_build/audit_batch.py --prepared build/xbox360-game \
  --unreviewed-prefix JSRF/ --limit 80 --offset 0 --output audit-jsrf-1.json
python3 -B ports/xbox360/game_build/audit_batch.py --prepared build/xbox360-game \
  --unreviewed-prefix MUSASHI/ --limit 80 --offset 0 --output audit-musashi-1.json
```
Ripetere con offset successivo, oppure --all per tutte le TU.
Il report raggruppa automaticamente la prima causa d'errore.

## Primo bootstrap originale

ActMan.cpp, Action.cpp e CTitleScreen.cpp usano esplicitamente le versioni
Jet2Decomp nella source tree nativa, senza interferire con gli overlay desktop.
La scelta è motivata dal confronto compilato: ActMan overlay richiede HWND e
m_GlobalPointers (ABI PC), il TitleScreen overlay introduce Host/NetLobby.
Il TitleScreen originale riduce il set di riferimenti indefiniti.
Il manifest registra reverted_overlay e mantiene hash origine/preparato.
JSRF/Jet2.cpp mantiene il flusso originale CActMan -> Init -> RunMainLoop,
con main int, restituzione esplicita e reset del puntatore globale.
Musashi evita la troncatura di un puntatore istanza host LP64; su PPC32
l'effetto resta quello originale. Sleep è un simbolo operativo esterno.

Cinque TU del nucleo di avvio (main, Musashi, Action, ActMan, TitleScreen)
compilate come veri oggetti G++ host e archiviate in jet2_game_bootstrap;
nessun link fittizio di servizi. Opzione JET2_LINK_BOOTSTRAP=ON per il
link reale, obbliga a specificare JET2_BOOTSTRAP_LIBRARIES. Non va eseguito
finché tutte le dipendenze operative e i percorsi errore di CMusashi::Init
e CActMan sono verificati. Il main esiste ma non è ancora gioco avviabile.

```sh
python3 -B ports/xbox360/game_build/audit_batch.py --prepared build/xbox360-game --bootstrap
python3 ports/xbox360/game_build/link_inventory.py build-ppc/libjet2_game_bootstrap.a build-ppc/libjet2_game_core.a
```

Per l'analisi dei simboli PPC usare --nm e --cxxfilt della toolchain.
Il report sottrae i simboli definiti nelle librerie incluse dall'unione
degli indefiniti: è un limite superiore (GC e selezione membri dell'archivio
possono ridurlo), non l'effettivo elenco degli errori del linker.
Nel primo audit di 80 altre unità JSRF, 79 hanno prodotto oggetti: 20 fold/filler
x86 non sono promozioni di logica. L'unico errore è il tipo eccezioni
PopMatrix noexcept in unità attore. Il report è batch_80_actor_host_report.json.

Inventario verificato sui cinque oggetti bootstrap: 123 simboli esterni
al gruppo (103 game/other, 7 matematica, 5 runtime C++, 4 sistema, 2 grafica,
2 audio); il report contiene ciascun simbolo, non stima percentuali di gioco.

## Chiusura delle dipendenze del bootstrap

Audit guidato dai simboli effettivamente richiesti: 27 TU, 19 compilate.
Promosse 15 unità originali (dati globali, shader lato game, input game,
regioni, collisioni, punti, lighting, timer, progressi e missioni).
Nel nuovo test GraphSearch **g_scratchPad proviene dal vero oggetto
JSRF/data_00231D40.cpp**: eliminata la definizione fixture. Il core reale
contiene 47 unità originali + supporto GUID; archivio di 48 oggetti.
Il bootstrap contiene cinque ulteriori unità in un archivio distinto.
Compilazione, archivio, link del programma test ed esecuzione host
con quattro marker di successo confermati.

Dai 123 simboli diretti esterni al solo bootstrap, il core ne fornisce 65,
58 rimangono esterni. Sommando tutte le unità dei due archivi, l'unione
degli indefiniti non risolti è 475 (limite superiore, include le sezioni
che il linker potrebbe non estrarre). Non è una percentuale di gioco.
I file closure_host_report.json e bootstrap_closure_inventory_host.json
danno diagnostiche e simboli, inclusi quelli diretti forniti e rimanenti.

## Integrazione dei servizi reali (confini concordati)

- Matematica: MMath/MMatrix/CollisionPlane staging nativo e
  MatrixStack/MatrixQuaternions overlay, compat intrin PPC. Questi devono
  sostituire le rimanenti fixture GraphSearch/regioni quanto il link
  riutilizza le funzioni reali; allocatore da CPU.
- Sistema: host/xbox360/sys_runtime.cpp, host/posix/kernel.cpp target
  e xapi_names.cpp -> host/files.cpp / memoria esplicita, senza stubs.
- Input/audio: host/xbox360/pads.cpp e sys_audio.cpp; PadHost e altri
  punti originali vengono compilati nel core, restano backend
  CreateInputManager, StartADX/ShutdownAdx/CreateSoundSystem e wrapper
  effettivi. Non promuovere automaticamente gli overlay PC.
- Grafica: ModelShaders e ModelMeshDraw compilati; MGameGLCreate,
  CreateDrawFactory, texture slots e percorso vblank devono collegare
  il backend Xenos reale. CTextureSlots ha un cast a DWORD valido
  PPC32, resta da verificare con le correzioni endian dedicate.
- File: FileGet/initFileManager derivano da FileTypeReaders; servono
  pipeline native32_endian, sized loader e gestione ownership della
  copia. I dati gioco restano esterni e non sono necessari al compile.

Non avviare un eseguibile gioco finché i simboli operativi non hanno
implementazioni native e i percorsi errore di inizializzazione sono
verificati. Le fixture restano esclusivamente nel test.

## Matematica MUSASHI reale e hook BE

Opzione -DJET2_USE_REAL_MATH=ON con repository contenente il modulo
x64/xbox360/portable_sse.hpp dell'agente SIMD. Il target riusa le cinque
unità effettive MMath/MMatrix/CollisionPlane/MatrixStack/MatrixQuaternions
e le implementazioni originali GameHelpers. Niente mock di vDistSquared,
PushMatrix/LoadMatrix/TransformVertex/PopMatrix o IsInVolume nel test:
i casi GraphSearch con matrice e regioni dentro/fuori dal cubo usano ora
quelle funzioni reali. Lo stato stack del test è memoria locale allineata
e inizializzata come l'originale; non è un'implementazione finta di
VirtualAlloc. Link GC elimina le routine inizializzazione non usate dal
test. Il gioco vero richiede invece il servizio memoria nativo.
Il test host ha prodotto JET2_REAL_GAME_MATH PASS (16 oggetti effettivi
del sottogruppo necessario, archivio, link e runtime con tutti i marker).
Il gate PPC necessita della toolchain; JET2_LINK_BOOTSTRAP impone ora
JET2_USE_REAL_MATH e lista esplicita di librerie backend.

Preparazione BE opzionale e rigorosa: dopo integrazione del modulo
ports/xbox360/native32_endian.py e sue trasformazioni WIDE approvate,
```sh
python3 -B ports/xbox360/game_build/prepare_game.py --native-endian --output build/game-native-be
```
Il flag non applica wide.py in blocco: usa apply_native32_endian
per-file prima dei fixup math/core, con SHA sorgente/preparato registrati.
Se il modulo manca il comando fallisce esplicitamente. Il helper BE
è stato verificato dall'agente endian su dieci file, la combinazione con
questo target deve ancora essere provata dopo merge.

## Gate integrato sul checkpoint a3e208c3

Verificato staging `--native-endian` e inventario deterministico sullo
snapshot effettivo integrato a3e208c3, con submodule c4180434. Compilati
tutti i 47 originali core e le cinque unità math reali (52/52) più GUID,
link ed esecuzione host: tutti cinque marker PASS, incluso
JET2_REAL_GAME_MATH PASS. Il target game link richiede ora
native_endian=true e real math, con backend reali espliciti.

Con `--native-endian` il preparatore seleziona un archivio separato
`jet2_game_native_data` per sette TU: FileManager, FileTypeReaders,
CTextureSlots, WideFiles, MapStageLoaders, PlayerFileLoaders, StageBin.
È un gate esplicito PPC32 (EXCLUDE_FROM_ALL) da compilare separatamente:
```sh
cmake --build build/xbox360-game-ppc --target jet2_game_native_data
```
Il corretto comportamento dei raw buffer va verificato su PPC32;
non usare cast troncanti per far compilare artificialmente l'host.
Audit host attuale: FileManager e WideFiles compilano; cinque bloccati
dai cast puntatore→DWORD/UINT LP64, da riesaminare sul target. Il
contratto XCreateSaveGame/signature/MU è dichiarato, e InterlockedExchange
usa un'operazione atomica GCC nativa. Il salto goto fail di FileManager
è sostituito dalle stesse istruzioni di cleanup nel suo scope originale.
Il report è native_data_host_report.json.

Il flag `--native-renderer` genera NativeRendererAliases.cpp tramite
l'helper verificato dell'agente SIMD (provenienza aliases.asm, nessuna
definizione fittizia). Testato inventario SHA e staging BE+renderer
sul checkpoint a3e208c3 con helper 92ea10cc. Il modulo renderer statico
separato dovrà includere questa unità generata, evitando doppioni math.

## Gate renderer e bootstrap controllato

Lo staging --native-renderer usa il generatore degli alias dal binario
originale; CMake include renderer_runtime.cmake dell'agente SIMD e aggiunge
solo le unità mancanti rispetto a core/bootstrap, senza duplicare math.
Il target `jet2_game_renderer_inventory` rileva simboli duplicati e
produce elenco import. Il link completo richiede tre gate:
--native-endian, --native-renderer e JET2_USE_REAL_MATH, su PPC32.
Il vero backend audio/input SDL-xenon si integra tramite
audio_runtime.cmake nel target gioco; SDL3::SDL3-static deve essere
disponibile. Gli altri backend CPU/storage/GPU restano librerie esplicite
JET2_BOOTSTRAP_LIBRARIES. Le calling convention MSVC sono adattate per
i sorgenti host target senza includere i tipi XTL nei file xsdk.

Inizializzazione nativa: CMusashi mantiene ordine e valori originali
ma verifica ogni risultato e puntatore prima di dereferire, con log
dello stadio che fallisce (math, matrice, grafica, input, font, batch,
gamma, audio, ADX e vertex buffer). CActMan non prosegue dopo un
errore d'inizializzazione, e il distruttore evita ReleaseTexture quando
il setup non è avvenuto. Il five-unit bootstrap è stato ricompilato
su staging BE+renderer (host 5/5 oggetti); esecuzione reale da verificare.
Il test_inventory ora usa argparse: i flag sono validi anche senza
argomento repo esplicito, correzione del fallimento CLI del run 52766365531.

Verifica ulteriore sul checkpoint e8dd9d64 integrato: test_inventory con
solo --native-endian --native-renderer (senza positional repo) PASS, 5/5
bootstrap, 21/30 closure, nessuna unità core ammessa fallita. Core 51
originali: Rumble originale, dati talk/save globali e LightStack. CSysTagManager
originale resta in gate PPC32 native-data, non nel core host: altri
texture handle sono puntatori rappresentati in UINT nativi (LP64 rifiuta).

## Gate dati di avvio e salvataggio

Il gate `jet2_game_native_data` ora contiene quindici TU: alle otto
precedenti aggiunge TitleFiles, CPlayDemo, CacheCarEndingFiles,
CCacheBuilder, FontGarageFiles, IconAndSprNormLoaders e CModel.
CPlayDemo usa l'originale su PPC32 (SetGlobal DWORD), non l'overlay
SetGlobalPointer PC. CModel inizializza il nome di salvataggio UTF16
con gli stessi code unit originali, indipendente dalla dimensione
wchar_t GCC. Su snapshot e8dd9d64, inventario BE+renderer passa,
5/15 oggetti host compilano (FileManager, WideFiles, FontGarageFiles,
IconAndSprNormLoaders, CModel), gli altri dieci bloccati per cast
puntatore→DWORD/UINT/int su host LP64; documentato nel report.

Quando il modulo CPU native32_save.py è presente e --native-endian è
attivo, lo staging richiama apply_native32_save per-file dopo endian,
prima degli altri fixup. Il campo manifest native_save espone la presenza
e il link gioco lo richiede (niente salvataggio non convertito).
Il gate non altera sdData per finalità di nuove opzioni: è solo
la migrazione della rappresentazione originale. Il modulo save
va verificato insieme al checkpoint merge prima dell'avvio.

## Batch menu e missione

Audit 80 TU aggiuntive mai incluse nei batch precedenti,
esclusi fold_/unwind_ x86: 66 oggetti compilati, 14 bloccati
(principalmente cast puntatori LP64 e alcuni tipi/API host).
38 originali ammesse (menu missione, system/save, tutorial/versus,
HUD scene, batch/cloth e mission geometry/modelli); gli overlay PC del
menu avanzato/online restano fuori. Questo non abilita nuove opzioni:
la selezione mira soltanto al gioco originale.

Il core ora contiene 89 unità originali, più le 5 vere MUSASHI math.
Sul checkpoint e8dd9d64 preparato con BE+renderer, 94/94 oggetti G++
compilati, archivio con GUID, link ed esecuzione host dei cinque marker
PASS. La lista positiva evita unità filler. Audit ripetibile
`--menu-batch` e report menu80_host_report.json.

Il modulo save CPU 5105c260 è stato provato sullo stesso snapshot
integrato: hook native32_save + SaveData overlay/codec applicati,
manifest native_save=true e test_inventory BE+renderer PASS.
CModel.cpp e SaveData.cpp staged hanno prodotto oggetti host.
La guardia target PPC del codec e il vero servizio storage restano
da verificare sul runner, nessun asset/ISO richiesto.

### Lotto attori originali

58/60 TU originali di Actor compilate in audit host; 56 promosse (due già selezionate), core 145 + 5 math = 150 oggetti. La baseline riprende la logica Xbox a 60 Hz anziché le varianti desktop TickRate. Ball.cpp resta fuori per cast ptr→UINT LP64; ThrownPickup.cpp resta fuori per firma PopMatrix. Inventario, compilazione, archivio, linker e cinque marker host verificati. Non equivale a completare il link del gioco. Il gate PPC `JET2_BUILD_GAME_AUDIO=ON` seleziona il middleware CRI e le unità audio/input originali senza duplicati; richiede il modulo audio della stessa revisione integrata.

### Gameplay, HUD e stage

85/102 TU originali compilano su LP64 host; 84 promosse al core (229 + 5 math), 12 HUD e Ball rimangono nel gruppo PPC32 esplicito perché il cast puntatore→UINT è intenzionalmente a 32 bit. StageObjectHelpers e loader modernizzati endian restano nel gruppo dati nativo, non nella baseline raw del core. Archivio aggregato senza duplicati (`ld -r`), staging verificato byte per byte. Cinque TU bootstrap reali ricompilate con i flag del gate. Restano 41 riferimenti diretti esterni al core (inclusi runtime, backend audio/render/system e loader); non sono 41 errori del link finale. Il link completo richiede i provider reali, il display Xenos e la disponibilità locale dei file del disco originale.

### Ultimo gruppo di logica stock

77 TU rimanenti verificate; 57 compilano individualmente dopo dichiarazioni native CreateThread/ExitThread/CopyFile/SetFileAttributes/XLaunchNewImage. 50 TU promosse nel core (279 + 5 math). COptionsPage e CTextRenderer riprendono header originali senza estendere le opzioni e la capacità del font. CStageObjectSet preserva il campo osservato nella ricostruzione originale senza scrivere oltre l'array; ThrownPickup usa la dichiarazione unica di PopMatrix. Il gruppo native-data PPC32 contiene 54 TU da validare sul target. Ricompilazione completa host 284/284, `ld -r`, archivio, test e cinque marker tutti riusciti; il bootstrap compile-only resta con 41 riferimenti diretti esterni al core, già classificati per provider. Non è stato generato un XEX del gioco completo.

### Primo link completo hardware (gate esplicito)

Il target `jet2_360_game` si configura solo con `JET2_LINK_BOOTSTRAP=ON` e staging `--native-endian --native-renderer` più helper draw-flow/save. Fornire `JET2_V4X_LIBRARY` (archivio assoluto o target reale), `JET2_V4X_ROOT`, `JET2_SHADER_PACK_DIR` (shader pubblici stock e present generati con `--include-present`) e SDL-xenon statico. I provider effettivi vengono costruiti negli archivi separati `jet2_360_gpu`, `jet2_360_host_renderer`, `jet2_360_native_services`, `jet2_360_host_audio`, `jet2_game_audio` e `jet2_game_audio_cri`, insieme a core, loader, renderer MUSASHI e bootstrap. L'avvio usa esclusivamente la factory display hardware `CreateXenosDisplay`, non quella offscreen. La modalità offscreen rimane una verifica separata, non uno pseudo-gioco. Il target `jet2_360_host_renderer_inventory` esamina gli archivi reali (incluso audio) e riporta simboli non ancora collegati. I draw scope di Action.cpp/ActMan.cpp sono stati rigenerati e compilati host con `ld -r` riuscito. Il primo link PPC completo non è ancora verificato.

### Alias linker originali e factory

Il port non copia alias o stub MSVC nel linker PPC. `native32_game_aliases.py` verifica 32 alias documentati nel `Jet2Decomp/src/JSRF/aliases.asm` fissato e i corpi originali sopravvissuti. Genera TU tipizzate per getter/setter, funzioni vuote o costanti solo dove provate dall'originale, segmenti, menu e sette `QueryInterface` che emettono le vtable GCC effettive. I getter usano membri, non offset né reinterpret di `this`. I factory conservano QueryInterface/AddRef/outer e status reali; le diverse classi non condividono una vtable binaria. Nessun fallback quando la prova cambia. 31/32 TU compilano host, aggregazione `ld -r` riuscita; CMRIFFFileFactory include controlli di layout PPC32 nel CSoundBuffer, lasciati al gate target. I due getter sono stati eseguiti su indirizzi reali LP64 con marker `JET2_NATIVE_GAME_ALIASES PASS`. L'opzione `JET2_BUILD_GAME_ALIAS_TEST` riusa gli oggetti native-data su PPC. Il gate full main richiede anche il modulo `native32_async` applicato allo staging (test inventario deterministico riuscito).

### Integrazione dei moduli nativi riusabili

Il gate full main esige writer dinamici LE (`native32_dynamic_texel`), compressore S3 decompilato (`native32_xgraphics`), loader asincrono (`native32_async`), save, render flow ed endian. La preparazione è stata verificata con tutti e sette i flag manifest attivi, 279 core, 86 native-data (54 originali/overlay + 32 alias), 5 bootstrap e 32 alias tipizzati; il renderer usa anche le TU XDK/XGraphics originali secondo il proprio modulo. `jet2_game_audio_init_probe` riusa gli archivi host audio, renderer, native services, GPU e alias/data originali già costruiti nello stesso build CMake; non ricompila un'altra copia del backend. Il link hardware resta un tentativo da verificare su PPC, e la prova WSI deve avvenire su console reale.
