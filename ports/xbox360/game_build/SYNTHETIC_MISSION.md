# Gate missione stock fino a setupProgress 2

**Obiettivo:** dopo il costruttore e l'Init reali, avviare il ramo story del
vero CActSequence con una selezione sintetica esplicita, senza eseguire il
cache builder, il titolo o una scena commerciale. Non è una prova del
menu titolo, gameplay o prestazioni del gioco.

- Una sola iniezione del test imposta gli indici chapter=3, mission=4,
  modalità mission manager normale e lo stato `PrepareStoryOrVsMission`.
  Il manager e i suoi figli vengono creati dal codice originale.
- L'intero scheduler ActionExec esegue QueueMssnBin/WaitMssnBin,
  QueueMssnDat/WaitMssnDat, QueueMark/WaitMark, ReadResourceList,
  LoadResources, QueueStage1/WaitStage1, QueueStage2/WaitStage2.
  I dati passano per FileManager, storage xsdk, parser e backend reali.
- Si controllano un BIN con un tag, il DAT con record e BatchDrawRecord per
  un triangolo, le due texture reali dei mark default (chiavi 0x102/0x103),
  il primo model set già caricato e il secondo realmente differito,
  il backdrop, la motion e la texture supplementare. Al secondo set si
  verificano entrambi i modelli, le liste e i buffer effettivi.
- Il test si ferma al primo setupProgress=2, nextSwitcherFunction=0xD,
  prima della chiamata successiva del padre a setupFromBin (setup3).
  Se il reader Stage2 ha ancora la transazione aperta, esegue soltanto
  FileManager::Exec0Default, non il manager missione. Nessuna modifica
  degli stati di completamento.
- Rilascia i mark con FileFree e distrugge CActMan; il marcatore finale
  richiede Jet2LifecycleClean. La gestione di un'uscita anticipata prima
  della creazione dello stage necessita delle correzioni lifecycle
  originali di CMission, in particolare la lista resources.
- Il marker del bundle deve essere presente prima di scegliere
  JSRF_DATA e JSRF_SAVE isolati. I file Z: dei mark sono collocati
  nella sottodirectory save/cache; non si usa una ISO o un dump.
  Le risorse sono primitive sintetiche, texture di geometria semplice
  e buffer PCM silenziosi ereditati dal fixture Init; nessun brano,
  effetto sonoro, logo, mappa o asset originale.

## Riproduzione

Preparare lo stesso albero e configurazione xsdk del main
(vedere ENVIRONMENT.md e workflow). Aggiungere
`-DJET2_BUILD_SYNTHETIC_MISSION=ON -DJET2_BUILD_SYNTHETIC_BOOT=ON`.
Il gate riusa gli archivi core/native-data/audio/renderer già compilati
e il backend Vulkan4Xenon offscreen; non ricompila il gioco per ogni
test e non dipende dall'eseguibile synthetic sequence.

```sh
cmake --build "$RUNNER_TEMP/jet2-game-core" --target jet2_360_synthetic_mission_bundle
```

L'artefatto comprende `jet2_360_synthetic_mission.xex`, fixture/ e
manifest JSON. Xenia usa GPU software D3D12 e audio abilitato;
limite 420 s, marcatore finale
`JET2_SYNTHETIC_MISSION PASS: original mission BIN/DAT, mark defaults, Stage1/2, setupProgress2, clean shutdown`.
I cinque marcatori intermedi sono anch'essi obbligatori.

**Stato:** sintassi host del vero harness verificata contro gli header
staged; esecuzione PowerPC/Xenia e lifecycle completi ancora da
confermare. Il test non prova la fedeltà dei contenuti, setup3,
gli script di missione, Present o rendering sulla console reale.
