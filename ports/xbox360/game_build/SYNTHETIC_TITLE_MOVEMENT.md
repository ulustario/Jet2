# Replay originale con movimento sul pavimento sintetico

## Gate indipendente

`JET2_BUILD_SYNTHETIC_TITLE_MOVEMENT=ON` produce
`jet2_360_synthetic_title_movement_bundle`: variante separata dal replay
neutro già collaudato. Non modifica codice/stati/tempi della fisica del gioco.
Riusa l'intero avvio CLogoScreen → titolo originale CPlayDemo → CMission
CMD72, lo stesso pavimento sintetico e il ciclo ADX con silenzio inventato.
La preset resta state=1, velocità iniziale zero, coordinate (1,0,-1),
angolo iniziale zero e controller=-1/screen4.

- Record 0: 8 tick, magnitude=0x7fff (~0,5), buttons=angle=0; sotto soglia
  del dash.
- Record 1: 12 tick, magnitude=buttons=angle=0, bit terminale 0x8000.
- Le pose meccaniche sono originali sintetiche, non animazioni del gioco.
  Da `PlayerAnimation.cpp` PoseSkating/PoseSkatingFast e PoseSlopeBlend,
  e tabella `g_playerAnimEntries` in PlayerStateTables.cpp, risultano gli
  slot supplementari 0x39–0x3e, 0x41–0x44, 0x4d–0x50, 0x5d–0x5e.
  Il nuovo generatore aggiunge solo questi slot (anche varianti tired),
  riusando gli stessi 18 nodi, pose da due frame, risorse e teardown.

## Verifiche richieste

Il reale CPlayerInput::Exec0 legge le due run dal file, aggiorna stick e
g_defaultStats; il reale CPlayer::Exec0/Exec1 esegue UpdateSkate,
ApproachTargetSpeed, UpdateSkateState/MoveStep e UpdatePose. L'oracolo
osserva input/history, frame counter, velocità, coordinate e contatti con
le due triangolazioni y=0. Non invoca direttamente queste funzioni e non
scrive alcun campo del player. Il log riporta tutti 20 campioni in unità
fisse di 10^-6: accelerazione sul piano, +Z, poi rilascio/decelerazione,
posizione sul piano, veri contatti e animazioni di skate/coast. Vengono
inoltre richiesti tutti i marker del replay precedente, fine naturale,
teardown risorse/attori e uscita guest 0.

`verify_title_movement.py` verifica indipendentemente tutti i campioni
rispetto alla formula flat-ground in PlayerSkate.cpp e valori di
g_defaultStats.move[0] in PlayerParams.cpp, con una tolleranza esplicita
per i float/contatti. Il selftest nega log mancanti, ordine errato,
input neutralizzato, traiettoria immobile, velocità zero e assenza di
contatti. La prova non dichiara prestazioni 360 reali, input fisico,
rendering visivo del giocatore o gameplay completo.

## Riproduzione

Usare la stessa toolchain/cache/blocchi del gate replay precedente, con
il nuovo flag CMake e bundle. Il workflow pubblico aggiunge il job
`xenia-titlemovement` senza eliminare o sostituire i precedenti.
`generate_boot_title_movement.py --out <nuova-directory>` genera una
fixture separata e verifica i byte freschi del replay prima di sostituire
i soli file playdemo00.dat e NSizeCom.bin. Gli hash nei manifest di
ascendenza vengono aggiornati. Nessun asset/stream del gioco. Il test
host riusa il parser precedente con macro JET2_SYNTHETIC_TITLE_MOVEMENT,
sanitizzatori e verifica invariata della missione, del pavimento, dei
modelli e dei bank silenziosi. Tutti gli 8 PPM/chronology e l'oracolo
delle 18 copie/10 CMP restano obbligatori.
