# Risorse sintetiche per la prova di spawn

Il target separato `jet2_360_synthetic_player_spawn_bundle` usa il backend del boot sintetico. Abilitare `JET2_BUILD_SYNTHETIC_BOOT` e `JET2_BUILD_SYNTHETIC_PLAYER_SPAWN` nella configurazione completa del workflow. Il risultato PowerPC è riportato nel [documento vivo](https://github.com/ulustario/Jet2/blob/xbox360-progress/ports/xbox360/PROGRESS.md). `generate_boot_player_spawn.py` parte dalla fixture character e cambia esclusivamente i propri file appena generati, confrontati con le versioni attese. Sostituisce il marker character con `JET2_PLAYER_SPAWN_FIXTURE_V1` e aggiorna i flag dello script nel manifest. Nessun asset del gioco originale, nessuna musica/voce protetta. Le forme e le pose sono geometriche inventate per esercitare i parser e il motore, non repliche del personaggio.

## Risorse

- Stage.bin: floor realmente validato dal parser, 4 vertici/2 triangoli +Y, bounds e flags 0x41. Nessuna iniezione di collisioni o player.
- Mission.bin: coordinate index0 typeSTART (1,0,-1), missionFlags[4]=0x2A per le tre opzioni stock dei ribbon opzionali, script nonblocking con CMD45 load char0, CMD52 load misc0, CMD73 spawn slot4, CMD87 wait 1 second, CMD77 delete child tree, CMD87 wait 1 second, CMD59 free char0, CMD66 free misc0. Otto condizioni/scritture mission flags 0x1B0..0x1B7 (non toccate dall'harness). Slot4 controller=-1, nessun pad o camera, reale CPlayerSlots/CPlayerInput/CPlayer (dopo esecuzione). Attese separate per non liberare le risorse durante distruzione del player.
- PlayerStatsBlock 0x2D68+0x24 con una sphere part reale, posizione/velocity/type, bounds, 8 probe points, 21 attach points su indici validi, finite move parameters di entrambe le righe. Shared stamina101 e char override137. Part models 1/5/9 sono risorse sintetiche realmente caricate, non puntatori clone o campi costruiti in memoria dal test.
- Shared .bin sparse motion source indices 0x4C,0x55,0x56,0x105 (D8/D9/DA e tired/long-idle da g_playerAnimEntries); ogni motion due frame 18 bone con T/R/S, scale1, pose neutra con una piccola rotazione distinta al secondo frame. Non popolati artificialmente tutti i 329 slot. Le pose effettive richieste dal primo tick vanno verificate via log su target: non è dichiarata compatibilità con tutti gli stati di skating.
- Player .dat MDLB: 19 nodi, root child chain di 18 joint e root sibling finale weighted mesh, secondo la reale CLayeredModel::ReadDrawKind/UnlinkLastSibling/BuildTree. Mesh FVF0x1218, 48 bytes/vertex, peso 0.5 e due indici osso packed0/1, normali e doppia UV, triangolo originale. Corpo index0 e supplemental 1/5/9, uno part-key, texture BC1 artificiali e una ribbon section9. Misc.bin vuoto dei tipi opzionali, Misc.dat primo gruppo slot2 con texture ribbon ball. Banchi comuni/personaggio silenziosi già testati nei gate precedenti.
- Host GCC ASan/UBSan-Werror: JET2_PLAYER_SPAWN_FIXTURE_HOST PASS (Mission.bin, Stage.bin, Player.bin, model/texture parsers, schema/colliders/motion values). Incremento dati generati circa58.3 KB.

Il comando `bash ports/xbox360/test_stage_validation.sh "$PACK" "$V4X_ROOT"`
verifica anche il manifest, la catena di condizioni e scritture, i due tempi
di attesa, lo slot di rimozione, le quattro coppie di chiavi e modelli e il
pavimento estratto dalla variante CMD73.

## Verifica su Xenia

Il job `xenia-playerspawn` avvia lo script durante la normale esecuzione della missione, dopo il controllo della visibilità a setup 3. Il test legge gli otto flag e le azioni dello scheduler senza creare attori, impostare flag o simulare contatti.

1. `LOAD` richiede entrambe le letture in coda, due registrazioni, i modelli 0/1/5/9, le quattro motion, tre texture e i due banchi.
2. `ACTOR` segue l'ID del figlio di `CPlayerInput` assegnato dinamicamente. Verifica slot 4, origine (1, 0, −1), stamina massima 137, nessun pad o camera.
3. `GROUND` richiede il riscontro del giocatore sul pavimento dello stage a Y=0, flags 0x41, e una posa finita a 18 articolazioni. `SAMPLE` e `TICKS` riportano i valori misurati.
4. `REMOVE` verifica CMD77 dopo 60 tick e l'assenza degli attori mentre le risorse sono ancora vive. `FREE` verifica CMD59 e CMD66 al termine della seconda attesa da 60 tick. Il PASS richiede anche il rilascio delle risorse e la chiusura del motore.

Il perimetro è limitato alla simulazione senza input o disegno dell'attore. Restano separati il test del frame di stage e il collaudo del gioco completo.
