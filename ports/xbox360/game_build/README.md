# Target di unità di gioco native PPC32

Non è il renderer né il port giocabile. Compila cinque unità **originali**
del gioco: FRNG, KeyNames, HudLayout, CharacterSoundTables e GraphSearch.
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
verificare entrambi i marker JET2_GAME_CORE PASS e JET2_GAME_LOGIC PASS,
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
Compilazione, linking ed esecuzione host G++ C++17 delle cinque unità reali
e del test passati il 30 dicembre; prova PPC/Xenia da avviare.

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
1. Far passare le cinque unità su xsdk, link e Xenia.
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
