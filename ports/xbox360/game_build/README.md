# Primo target di gioco nativo PPC32

Non è il renderer né il port giocabile. Compila due unità **originali del gioco**
(FRNG e KeyNames) senza riscriverne la logica. L'inventario della source tree è
separato per rendere misurabile la selezione delle prossime unità.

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
verificare il marker JET2_GAME_CORE PASS e l'uscita con codice zero. Il test
verifica il costruttore, la sequenza del generatore, il seed e il collegamento
della tabella originale. L'ABI è verificata con static_assert.
Per test host senza xsdk: configurare una directory distinta con
-DJET2_CORE_HOST=ON e -DJET2_PREPARED=..., compilare e usare ctest.
Nessun asset di gioco o ISO incluso.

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
1. Far passare le due unità su xsdk, link e Xenia.
2. Estrarre dal manifest le unità game logic prive di dipendenze grafiche;
   aggiungere gruppi CMake espliciti e diagnostiche macchina per unità,
   con errori di include, ABI e linker classificati separatamente.
3. Definire ABI nativa e adapter XTL/CRT sulla base delle API xsdk;
   sostituzioni SIMD portabili o VMX a livello di singola funzione;
   ripristinare/controllare i layout delle strutture originali.
4. Adottare le patch portabili e i lettori endian-target già isolati,
   senza applicare in blocco i cambiamenti per puntatori x64.
5. Link completo con backend null e caricamento dati, poi Xenos/Vulkan 1.0,
   input/audio reali e shader offline; collaudo su Xenia e su console.

Verifica iniziale locale: inventario ripetuto e digest per file passati
sul checkout precedente al checkpoint (589 unità, 2 ammesse, 587 da
riesaminare); la compilazione PPC è non ancora eseguita sul ramo, la
toolchain non è presente in questo ambiente. I test su checkpoint
integrato saranno il prossimo gate. I target desktop restano intatti.
