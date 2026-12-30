# Gate sintetico Stage visibility (setupProgress 3)

Estensione separata del gate missione già verificato nel run28. Non sostituisce il test storico setupProgress2. Il target nuovo compila **lo stesso** `synthetic_mission.cpp` con `JET2_SYNTHETIC_STAGE_VISIBILITY`; senza define il preprocessato è identico al baseline (verificato con GCC host). Non modifica i sorgenti del motore.

## Asset

`generate_boot_stage_visibility.py --out <nuova-directory>` richiama il generatore missione originale e modifica solo il proprio Stage.bin appena creato, verificato byte per byte. Aggiunge `fixture/synthetic_stage_visibility.id` e un manifest aggiornato. In StageVisual: sei piani di cubo ±10, una sottoregione ±5, un indice visibile 0, due oggetti e due modelset già presenti nel baseline. Nessun dato del gioco reale, musica, player o script. File Stage.bin finale 9056 B.

## Gate reale

1. Original CMusashi/CActMan/CActSequence Init, stessa selezione esplicita story chapter3/mission4 della fixture precedente, caricamento reale BIN/DAT, mark defaults, Stage1/Stage2 e drain FileManager.
2. Verifica stato 2 originale e assenza di stage/singleton; esegue **un** CActMan::ActionExec, lasciando CMissionManager::finishMissionLoad -> setupFromBin -> CMission::CreateStage (nessuna chiamata/iniezione diretta, no Stage fake).
3. Richiede setupProgress3, manager case7, stato missione 0xF dopo immediate commands vuoti, reale stage object manager figlio, geometry/graph singleton e stage FileGet invariato. Motion del backdrop deve essere avanzata da zero a 0.005: CStage::Exec0Default è l'unico caller di AdvanceBackdropMotions nella missione.
4. `Jet2CheckLoadedStageVisibility` richiede il binding g_stageRegions.visuals alla stessa StageVisuals del file reale. Esegue FindRegion e UpdateVisibleRegions/IsVisible originali per centro, confine ±5, ±6 fuori subregione, fuori volume ±11 e reset bitmap; non invoca SetVisuals e non altera stato setup.
5. Richiede zero player, termina prima di qualsiasi draw o altro stato missione. Il cleanup originale deve liberare stage visual binding e geometry/graph singleton; Jet2LifecycleClean resta obbligatorio. Exit0 con marker unico.

Marker nuovi:
- `JET2_SYNTHETIC_STAGE_VISIBILITY ENTRY: one original scheduler tick`
- `JET2_SYNTHETIC_STAGE_VISIBILITY SETUP3: real manager, stage and geometry singletons`
- `JET2_SYNTHETIC_STAGE_VISIBILITY REGION: center/border/outside, bitmap reset, actual CStage motion tick`
- `JET2_SYNTHETIC_STAGE_VISIBILITY PASS: real setupProgress3, CStage tick, visibility, clean shutdown`

## Stato delle verifiche

- GCC host ASan/UBSan -Werror su decoder Stage.bin reale: PASS (`test_stage_visibility_fixture.cpp`, piani/offset/count/index e fixture malformate).
- GCC host syntax check harness con tipi staged originali: PASS, entrambi modi. Senza define nuovo, output preprocessato identico al baseline. Non conferma ABI PPC32 o esecuzione.
- Compilazione PowerPC, Xenia e cleanup effettivo del nuovo gate: da eseguire. Non dichiariamo missione giocabile, video o prestazioni.
