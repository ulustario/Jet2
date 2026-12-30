# CPU/memoria: carico rappresentativo e riferimenti indipendenti

## Dati confermati nei sorgenti originali

I limiti seguenti sono capacità di strutture del gioco, non il numero di
oggetti effettivamente presenti in una mappa. I commenti sulle dimensioni
si riferiscono alla ricostruzione dell'ABI originale PPC32 candidato (Xbox
originale x86 a 32 bit).

| Sorgente | Dato |
|---|---|
| JSRF/Event/Action.hpp; ActMan.cpp, GetFreeActionID | 7668 slot azioni, 461 globali e 256 bucket di ordinamento draw. La scansione degli ID cerca il primo slot libero, con estremi inclusi. |
| JSRF/Stage/CStageObjectManager.cpp | Range stage 0xEC..0x10EC = 4097 slot; range set 0x10EE..0x10F8 = 11 slot. Le categorie sono 24, con due passaggi count/copy e buffer temporanei per categoria. |
| JSRF/Mission/MissionObjectManager.cpp | ID missione 0x12B2..0x13B2 = 257 slot inclusivi, condivisi tra manager/membri. |
| JSRF/Actor/CPeopleList.cpp; CPeople.hpp | Record 20 byte, terminatore 0xFF; kind >=0x31 termina, variant >=0x28 salta. Non c'è un limite fisso al numero di persone nella linked list. Walker 0xCC byte, bird 0xD0 byte. |
| JSRF/Actor/CPeopleList.cpp | Due passaggi di aggiornamento (distanza <400; seconda fase <=400 con flag attivi), tre passaggi di draw (base, shadow, outline entro 50). Bird ha no-op shadow/outline. |
| JSRF/Actor/CPeople.cpp; Player/CPeopleShared.hpp | Update ricerca il giocatore più vicino fino a quattro posizioni; nove stati. QueryCollisions accoda una AABB per movimento attivo. |
| JSRF/Stage/CAnimatedStageObject.hpp; CStageHitObject.hpp; CTumblingStageObjects.hpp | Esempi dimensioni 0xB8, 0xF0 e item 0x1D0 byte. Non equivalgono a dimensione media di tutti gli oggetti. |
| JSRF/Files/SaveData.hpp | ScratchPad condiviso 128 KiB (layout ricostruito). Non renderlo concorrente senza prova sui suoi consumatori. |

Il limite ID è un limite di **slot**: non garantisce che una scena possa
riempirli tutti. Le CPeople sono liste interne, non ciascuna azione
autonoma. L'originale GetFreeActionID restituisce -1 in caso di esaurimento;
i call-site che creano oggetti devono conservarne la gestione e non
trasformare -1 in un indice. Il test replica la scansione su tabella
sintetica, non chiama CActMan.

## Riferimenti pubblici, senza acquisire asset o codice generato

- [Autore del port Vita, pre-release](https://www.reddit.com/r/vitahacks/comments/1ysmku6/prerelease_jet_set_radio_future_on_the_psvita/):
  riferisce che pedoni, corvi e oggetti sono CPU-bound; molte scene
  raggiungono 60 fps, ma in parti di 99th Street scende intorno a 25.
  È un'osservazione dell'autore su un'altra CPU, non una previsione Xenon.
- [JetSetRadioFuture-X360, README](https://github.com/EduDicaseGameplay/JetSetRadioFuture-X360):
  port static-recomp distinto dal nostro, XDK ufficiale. L'autore dichiara
  14 stage provati su hardware e 15 transizioni in una sessione di 20 minuti;
  le misure v44 sono circa 28.7/28.9 fps medi su Dogenzaka/99th Street.
  Attribuisce i miglioramenti a minori round trip di memoria, mixer meno
  bloccante e geometria residente GPU. Non considera ancora provati salvataggi,
  storia e boss. Queste sono misure riferite dall'autore, non nostre.
- [memory.h](https://github.com/EduDicaseGameplay/JetSetRadioFuture-X360/blob/main/x360/runtime/kernel/memory.h) /
  [memory.cpp](https://github.com/EduDicaseGameplay/JetSetRadioFuture-X360/blob/main/x360/runtime/kernel/memory.cpp):
  riserva una finestra di 256 MiB per indirizzi guest x86 (64 MiB regione
  fisica, pool 32 MiB e stack separati), commit a richiesta e allocatore
  di range; traccia memoria libera, blocchi e dimensione del blocco maggiore
  quando fallisce un'allocazione. Noi non emuliamo indirizzi guest: manteniamo
  VirtualAlloc/Free nativi e ownership; su hardware sarà utile misurare
  picco, frammentazione e massimo blocco disponibile anziché introdurre
  artificialmente quella finestra.
- [guestlock.cpp](https://github.com/EduDicaseGameplay/JetSetRadioFuture-X360/blob/main/x360/runtime/kernel/guestlock.cpp) /
  [host.cpp](https://github.com/EduDicaseGameplay/JetSetRadioFuture-X360/blob/main/x360/runtime/core/host.cpp):
  la ricompilazione serializza codice guest per preservare le assunzioni
  originali ADX su SuspendThread/priorità; usa wake/handoff e timeslice 4 ms,
  con polling limitato 2 ms sul thread principale. Il commento riferisce
  costo di handoff 12–20% in Dogenzaka su hardware. Stack host 4 MiB perché
  il codice tradotto annida frame. La nostra soluzione è diversa: pthread
  nativo, pause cooperative e lock CRI espliciti. Non importare un lock
  globale, busy spin o affinità a priori.
- [files.cpp](https://github.com/EduDicaseGameplay/JetSetRadioFuture-X360/blob/main/x360/runtime/kernel/files.cpp):
  protegge seek+transfer dello stesso handle con mutex per file; importante
  in presenza di cursori condivisi. Il nostro pread/pwrite usa offset
  esplicito, lease protegge lifetime, il cursore sincrono condiviso resta
  responsabilità del chiamante. Se emerge un call-site che lo condivide in
  produzione, serializzare per file, mai col lock globale.
- [ab.cpp](https://github.com/EduDicaseGameplay/JetSetRadioFuture-X360/blob/main/x360/runtime/core/ab.cpp):
  alterna configurazioni ottimizzate/di riferimento ogni dieci secondi e
  annota nel log. Idea utile per verificare in seguito le singole modifiche
  su console con stessa scena, stessa telecamera e stessa qualità.

Non abbiamo importato questi runtime, asset, SDK o codice generato. Sono
riferimenti per formulare misure e confronti indipendenti.

## Probe riproducibile

`ports/xbox360/runtime/cpu_memory_stress_probe.cpp` collega l'archivio
`jet2_360_native_services` reale. Il cross-check host usa le sole primitive
SDK mock già previste dalla suite; non sostituisce le funzioni del runtime.

Tre profili sintetici (persone, azioni stage, azioni missione, buffer VM):
(128,256,64,2 MiB), (512,1024,128,8 MiB), (1024,4097,257,16 MiB).
Sono scenari scelti per stress, non stime dei conteggi veri dei livelli.
Due cicli di tre transizioni, sovrapposizione prima di liberare la scena
precedente, commit e tocco di ogni pagina. Due worker nativi effettuano
1024 allocazioni/tocchi/free ciascuno, 16 blocchi attivi per worker.
Ogni scena crea 128 derivati di proprietà WideOwnSized, inclusi figli
annidati, e li libera tramite VirtualFree reale.

Le persone sintetiche usano allocazioni CRT delle dimensioni originali;
gli oggetti sintetici usano il provider XAPI esplicito con le tre taglie di
esempio, per esercitare entrambi i confini. Conta i passaggi in base alle
condizioni originali, calcola checksum deterministico, verifica i range
ID anche a saturazione. Non esegue CPeople::Update, fisica, spline, collisioni
o D3D reale. I counter shadow/outline sono dei passaggi della lista anche
quando il metodo del bird non disegna; non contano draw call.

Verificato host UBSan, quattro esecuzioni consecutive identiche:

`XENON_CPU_STRESS PASS: 6 transitions, 144 frames, 215616 nearest candidates, 279648 object visits, 24 MiB overlapping VM, 2048 concurrent heap ops, checksum=244a9798; no timings`

Heap blocchi/byte/canary e registro WideOwn tornano al baseline; nessun
claim sul frame rate. Il picco di 24 MiB è il solo payload VM sovrapposto
della fixture, non RAM totale del titolo; non rappresenta texture, shader,
audio, process/system, metadata e stack. Parte delle prove OS/ownership
inferiori è già validata su Xenia; **questo nuovo probe non ancora**.

## Prossimo collaudo

Prima provare la stessa fixture PPC/Xenia, confronto counter/checksum
esatto. Poi, con una copia legittima del gioco e console reale, rilevare
per frame contatori azioni attive, pedoni/corvi vicini/lontani, code
collisioni, tempo di update/draw CPU, attesa lock e vblank, picchi e delta
RAM per transizione, eventuali esaurimenti ID e frammentazione. Campionare
la medesima visuale di Dogenzaka e 99th Street, Garage come controllo e
almeno 15 transizioni; distinguere percentile e frame pacing, non soltanto
FPS medi. Non introdurre culling supplementare o thread/pinning prima di
aver verificato l'esperienza originale stabile. Nessun risultato Xenia va
interpretato come previsione di prestazioni Xbox 360 fisica.
