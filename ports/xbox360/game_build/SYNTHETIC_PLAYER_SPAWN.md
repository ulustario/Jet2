# Risorse sintetiche per la prova di spawn

Parser verificati su host. **CMD73 non ancora eseguito sul target**. Dipende da character script PASS e floor QueryStage/TraceSegment PASS. `generate_boot_player_spawn.py` parte dalla fixture character e cambia esclusivamente i propri file appena generati, confrontati con le versioni attese. Sostituisce il marker character con `JET2_PLAYER_SPAWN_FIXTURE_V1` e aggiorna i flag dello script nel manifest. Nessun asset del gioco originale, nessuna musica/voce protetta. Le forme e le pose sono geometriche inventate per esercitare i parser e il motore, non repliche del personaggio.

## Risorse

- Stage.bin: floor realmente validato dal parser, 4 vertici/2 triangoli +Y, bounds e flags 0x41. Nessuna iniezione di collisioni o player.
- Mission.bin: coordinate index0 typeSTART (1,0,-1), missionFlags[4]=0x2A per le tre opzioni stock dei ribbon opzionali, script nonblocking con CMD45 load char0, CMD52 load misc0, CMD73 spawn slot4, CMD87 wait 1 second, CMD77 delete child tree, CMD87 wait 1 second, CMD59 free char0, CMD66 free misc0. Otto condizioni/scritture mission flags 0x1B0..0x1B7 (non toccate dall'harness). Slot4 controller=-1, nessun pad o camera, reale CPlayerSlots/CPlayerInput/CPlayer (dopo esecuzione). Attese separate per non liberare le risorse durante distruzione del player. Il fixture non avvia ancora lo script.
- PlayerStatsBlock 0x2D68+0x24 con una sphere part reale, posizione/velocity/type, bounds, 8 probe points, 21 attach points su indici validi, finite move parameters di entrambe le righe. Shared stamina101 e char override137. Part models 1/5/9 sono risorse sintetiche realmente caricate, non puntatori clone o campi costruiti in memoria dal test.
- Shared .bin sparse motion source indices 0x4C,0x55,0x56,0x105 (D8/D9/DA e tired/long-idle da g_playerAnimEntries); ogni motion due frame 18 bone con T/R/S, scale1, pose neutra con una piccola rotazione distinta al secondo frame. Non popolati artificialmente tutti i 329 slot. Le pose effettive richieste dal primo tick vanno verificate via log su target: non è dichiarata compatibilità con tutti gli stati di skating.
- Player .dat MDLB: 19 nodi, root child chain di 18 joint e root sibling finale weighted mesh, secondo la reale CLayeredModel::ReadDrawKind/UnlinkLastSibling/BuildTree. Mesh FVF0x1218, 48 bytes/vertex, peso 0.5 e due indici osso packed0/1, normali e doppia UV, triangolo originale. Corpo index0 e supplemental 1/5/9, uno part-key, texture BC1 artificiali e una ribbon section9. Misc.bin vuoto dei tipi opzionali, Misc.dat primo gruppo slot2 con texture ribbon ball. Banchi comuni/personaggio silenziosi già testati nei gate precedenti.
- Host GCC ASan/UBSan-Werror: JET2_PLAYER_SPAWN_FIXTURE_HOST PASS (Mission.bin, Stage.bin, Player.bin, model/texture parsers, schema/colliders/motion values). Incremento dati generati circa58.3 KB. Nessun test runtime o compilazione PowerPC di questa variante per ora.

Il comando `bash ports/xbox360/test_stage_validation.sh "$PACK" "$V4X_ROOT"`
verifica anche il manifest, la catena di condizioni e scritture, i due tempi
di attesa, lo slot di rimozione, le quattro coppie di chiavi e modelli e il
pavimento estratto dalla variante CMD73.

## Successiva verifica reale

Eseguire dopo risultato floor, nel normale CMission::RunCmds, senza chiamare CPlayer ctor direttamente e senza bloccare il primo tick fisica. Assert actual loaded ressources e flags; CPlayerInput slot4 e child CPlayer reali, charId0, no camera, frameCounter avanza, position/ground/radii/pose finite; evitare asserzioni di stabilità non osservata su target. Despawn opcode77 deve far sparire i due attori tramite scheduler prima delle due free, controllare texture/motion/sound/misc/registry e Jet2LifecycleClean. Se emerge un problema originale di campo non inizializzato o dipendenza, correggere la causa reale ed aggiungere regressione: non silenziare metodi, compilare fallback fittizi o alterare lo stato per forzare PASS.

Nessuna affermazione di gioco completo, input, movimento giocabile, video o prestazioni.
