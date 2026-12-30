# Xbox 360 — stato endian e lettori asset

**Checkpoint documentale**: `6d6308c32a9d62063a7f14e8077a17dc4fe625ad` (integrazione), con contributi successivi `987e1e56` e `2e4548ba` (Event, in attesa di integrazione/verifica). Questo file descrive una parte del port, non una release giocabile. Aggiornare le righe quando cambia il livello di prova, con riferimento esatto al run/commit.

## Strategia

- PPC32 big-endian nativo, risorse Xbox originale little-endian. Non si scambiano indiscriminatamente tutte le parole: BYTE, stringhe, padding, blocchi BC1/2/3 e pixel serializzati conservano l'ordine del formato.
- `Xbox360Disc.hpp`: lettore/scrittore esplicito, numeri signed, float, LE/BE, accessi disallineati e controlli di dimensione/overflow. I lettori verificano prima offset, conteggi, capacità e intervalli, poi convertono i campi numerici.
- `WideFiles.cpp/.hpp`: copie native di strutture con puntatori, modelli e animazioni; registrazione ownership tramite WideOwn/WideOwnSized. Offset file non sono puntatori nativi; nessuna relocation doppia. La vita della copia è legata al file o, per effetti condivisi, alla singola istanza fino all'ultima reference.
- `ports/xbox360/native32_endian.py`: trasformazioni di callsite reali con anchor esatte, applicate solo al sorgente PPC32 staged dopo gli overlay; non usa i widening desktop x64.
- Verifiche sintetiche senza dati commerciali; per collaudo di compatibilità completo servono asset dalla copia originale autorizzata dell'utente **in locale**, non inclusi nel fork, Release, cache o artefatti GHA. Non sono state importate ISO o musiche del gioco.

## Matrice di copertura

Legenda: **Xenia** = un XEX di prova sintetico eseguito sul guest e marker verificato; **Host** = test sintetico host compilato/eseguito; **PPC compile** = compilazione target riuscita, non implica esecuzione; **Codice** = implementato, prova ancora necessaria. Gli identificativi sono commit dei singoli contributi, non necessariamente il commit del workflow aggregato. Nessuno stato equivale a verifica con l'intero disco.

| Famiglia | Confine convertito / integrazione | Commit e stato |
|---|---|---|
| Primitive e grind paths | Letture 16/32/64 bit, float, record rotaie, allocazione; toolkit comune | [db084a5](https://github.com/ulustario/Jet2/commit/db084a525491a915ec1ac17de8771176e5646cc0), Xenia [job](https://github.com/ulustario/Jet2/actions/runs/52758167683/job/163292478071) |
| FileSection + Motion | Offset relativi, tabelle bones, chiavi traslazione/rotazione/scala, spare bones; copia separata bounded | `642f5a2e`; incluso in Misc/Player e test successivi |
| Camera | Vettori e keyframe signed, Z negato secondo originale, roll/fov e intervalli | `4998be5a`; host UBSan PASS confermato; Xenia nei lettori che lo usano |
| Misc.bin | Due livelli contenitore, motion/camere, WideOwn, collegamento reale dopo FinishRead | `f5388a4e`; Xenia [misc](https://github.com/ulustario/Jet2/actions/runs/52770368316/job/163339964584) |
| Player.bin e shared anims | [Batch 35](https://github.com/ulustario/Jet2/actions/runs/52821595772/job/163511142126), l’offset al collider non era rilocato. [Batch 36](https://github.com/ulustario/Jet2/commit/5b4ca3fc5b1b1ea7a3fecf6a104efa151090ba38), indirizzi PPC32 delle parti e dei flag riferiti alle rispettive copie, prova host superata. | [Run 36](https://github.com/ulustario/Jet2/actions/runs/52824094041) in verifica |
| Model/FVF e Player.dat | Nodo/mesh/part/material/sphere, albero con controllo offset, indici WORD e vertici DWORD tipizzati; flags CModel e texture bounded | `53a6a69e`, `27a493c6`; Xenia [model](https://github.com/ulustario/Jet2/actions/runs/52770368316/job/163339964582), [meshconvert](https://github.com/ulustario/Jet2/actions/runs/52770368316/job/163339964669); fixture sintetiche |
| Texture | Dimensioni e header nativi; pixel packed LE fino al confine upload, BC raw; hash/solid/unswizzle separati; texture dinamiche gestite dal lavoro SIMD/GPU | `27a493c6`, GPU `9aab063b`; Xenia [texture bytes](https://github.com/ulustario/Jet2/actions/runs/52770368316/job/163339964691) |
| Stage.bin + t.bin/t.dat + modelsets | Collisioni, rotaie, shared paths, visuali e zone; riferimenti texture, modelli, motion backdrop; loader reali | `79499c46`, `b65c41d3`; Host ASan/UBSan PASS, Xenia [stage](https://github.com/ulustario/Jet2/actions/runs/52770368316/job/163339964593) |
| Map.bin e Map.dat | Tabelle typed, stats, Roboy, path, slot e registro texture; loader readMap | `dcedc638`; Host ASan/UBSan PASS, Xenia [map](https://github.com/ulustario/Jet2/actions/runs/52770368316/job/163339964585) |
| Progress/Font/Logo/SprNorm | Gruppi boot bounded, texture e buffer condiviso con regole originali | `11e202bb`; Host ASan/UBSan PASS, Xenia [bootresources](https://github.com/ulustario/Jet2/actions/runs/52770368316/job/163339968036) |
| Title.bin/dat, Cache, PlayDemo | Tabella path con relocation native PPC32, bitmap cache OOB, 7 modelli e motion0, input WORD e sentinel, camera; playdemo chapter shift | `779d61fd`, fixture rettificata `e7b378e2`; Xenia [titlecache](https://github.com/ulustario/Jet2/actions/runs/52770368316/job/163339968016) |
| Garage.bin/dat | Key/motion/Roboy, versus menu records, stats, due gruppi texture e modello, rollback | `5dd0007f`; PPC PASS confermato dal coordinatore; compilazione presente nel run [52770368316](https://github.com/ulustario/Jet2/actions/runs/52770368316) |
| CharIcon/CurrentCharIcon/Ending | 3 key e 3 ModelNodes posseduti dall'icona, texture bounded, Ending fino a 5 texture | `9ce8176e`; PPC PASS confermato dal coordinatore; compilazione presente nel medesimo run |
| Mission.dat | Indice signed sentinel univoco, matrice, modelli, batch mesh stride 32 e limite triangoli | `62db5f42`; gate PPC typed loader compilato, verifica completa con file reale da fare |
| People.bin/dat | Key, motion variant/shared, model flags/shader/modes originali, referenze e null | `4f7a76e8`; gate PPC typed loader compilato |
| StageObj/CarObj.dat | Texture, gruppi model, flag originali, collision tree normalizzato (nodi/vertici/triangoli) | `c38ecf1b`; gate PPC typed loader compilato |
| StageObj/CarObj.bin | Tabelle numeric typed, rail/child, track, box, TagData relativo, volumi/marks/vertici/matrice; pad raw | `ccedb8f7`; gate PPC typed loader compilato |
| Mission.bin | Region, spawn, pickup, script DWORD, stringhe raw, object list, grafo/tag/talk/challenge, percorsi AI, replay WORD, NPC/enemy schema per kind | `8bc159f0`; sintassi + anchor strict verificati, fixture target/asset reale da confermare |
| Enemy.bin/dat | Indirezione texture/modelli, flag per specie, collision/keys/motions, scelta draw mode originale | `57cf0253`; sintassi/strict PASS; target completo da verificare |
| Effect.bin/dat condivisi | Catene inline, gruppi texture/modelli e part key, params scalar ranges, ownership per ParticleParams, release refs | `dd5823e1`; sintassi/strict PASS, runtime target da verificare |
| Misc.dat | 8 gruppi, capacità, Giza/shadow, rollback; collegato al boot | `f0b590f0`; Codice, test sintetico pronto, compilazione pendente |
| Mark + MarkDefault | List/Model/Wall/Keyboard/font, key/model, texture bucket, motion/camera, BC3 raw 1 MiB e fixed key registration | `81eaeeea`; Codice, test sintetico pronto, compilazione pendente |
| Event DAT/BIN non audio | Catene eventi, modelli/layered/shadow/look/cloth, texture, effetti indipendenti, key, camera, motion e cloth nativi; hook sul reale EventFiles overlay che conserva scene/dialogue patch audio | `987e1e56`, `2e4548ba`; Codice, test sintetici pronti, integrazione/compilazione da verificare |

## Evidenza negativa e limiti

- Run [52770368316](https://github.com/ulustario/Jet2/actions/runs/52770368316), commit 6d6308c3: risultato complessivo **failure**, nonostante i singoli XEX elencati siano riusciti. Il job [xsdk-probe](https://github.com/ulustario/Jet2/actions/runs/52770368316/job/163333829745) mostra compilazione riuscita per le prove Misc, Player, model, stage/map, boot, title, garage, icone e Mission/People/Stage/Car typed loaders, ma failure per **loader nativi effettivi del gioco**, frame mixer, renderer/inventario import e archivio audio/input. Non nascondere la differenza tra un XEX sintetico e il link del gioco.
- Gli ultimi contributi Misc.dat, Mark ed Event sono stati salvati via connector con computer cloud indisponibile; nessuna dichiarazione di test locale/PPC per questi commit prima della conferma del coordinatore.
- Schemi derivati dai lettori originali. Dati rari (es. Mission.bin liste BC non vuote, alias in formati non osservati, padding/nonconsumati) rimangono fail-closed, non si indovinano i campi.
- Ancora da chiudere il collaudo completo dei loader Event/Mark, custom tag editing e serializzazione salvataggi (coordinati con CPU/SIMD), TalkEvent/TalkCam e qualsiasi percorso laterale non coperto dai test; verificare la dimensione logica di lettura indipendentemente da eventuale cache write arrotondata.
- Dopo il link del gioco: primo avvio reale con risorse locali, verifica progress/title/garage, caricamento stage, collisioni, gameplay, missioni, audio, tag e salvataggi, prove di unload/reload e uso memoria. Poi test lunghi Xenia e su Xbox360 reale. Obiettivo iniziale riprodurre qualità, comportamento e prestazioni dell'Xbox originale; niente texture/effetti migliorativi o modifiche opzionali prima di stabilità, risoluzione massima futura 1080p.

## Regola di aggiornamento

Per ogni nuovo gate indicare commit integrato, job, marker del guest, eventuali input sintetici e differenze rispetto al percorso reale. Registrare anche i fallimenti e la correzione; non attribuire un PASS a una compilazione non eseguita. La cache contiene solo strumenti/output verificati necessari alle build successive, non risorse originali o copie ripetute di archivi temporanei.
