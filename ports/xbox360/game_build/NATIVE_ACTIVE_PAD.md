# Input nativo: pad logico attivo e primo gameplay controllabile

## Correzione ABI e verifiche (host, non ancora guest)

Nel sorgente originale `PadHost.cpp` i quattro `Inputs` da 0x40 sono
seguiti, a indirizzo originale +0x100, dalla copia `g_activeControllerInput`.
`CPlayerInput::Exec0Default` legge tramite `g_padIndices =
{0,1,2,3,4,0,0,0}`: il 4 è il pad **logico attivo**, non una quinta porta
hardware. L'accesso `g_inputs[4]` è fuori limite in C++, e GCC/PowerPC
non deve dipendere dal posizionamento VC7. La costruzione di `CPlayerInput`
per `CMD72` in story single-controller produce precisamente controller4.
Il replay precedente usa invece state1/controller=-1; CMD73 usa un
personaggio senza camera. Entrambi lasciano scoperto il percorso di gioco.

La correzione in `native32_core.py` trasforma solo le cinque unità
native effettive provenienti dal submodule (`CPlayerInput`, `PadHost`,
`PlayerRumble`, `Rumble`, `CMission`); nessuna modifica al codice PC sovrapposto.
`native_pad_select.hpp` sceglie i quattro pad fisici o la copia attiva
aggiornata dall'originale `readInput`, preservando gli alias originali
5..7->0 e gli stati non interattivi. Indici non validi non leggono memoria
fuori limite. Rumble conserva la selezione del pad fisico attivo per il
logico4 e ignora indici non validi. Le due query di CMission,
`FindPressedController` e `FindUnpluggedController`, usavano accessi
diretti fuori limite anche in `RunCmds` con flag pausa disattivato.
Scelgono ora il pad logico 0..4, esplicitamente distinto da g_padIndices;
il risultato resta una porta fisica valida e gli stati 0/7/0xB sono invariati.
`TickRate.cpp` del port PC non fa parte
della build stock 60Hz nativa corrente (non estendere questa patch a quel
modulo senza un gate specifico).

Controlli host: test staging su cinque unità originali, nove accessi
sostituiti, anchor fail-closed; sintassi delle cinque unità contro header
staged reali; `test_native_active_pad.cpp` compila il **vero** PadHost
adattato, con sole sorgenti di controller sintetiche e funzioni
matematiche host. ASan/UBSan, `-Werror` (sorgente originale: sola eccezione
warning aggregato `{0}`), quattro porte, snapshot, cambio controller
attivo, alias/indici invalidi, route rumble, `InitInputs` e `readInput`.
`test_native_mission_pad_readers.cpp` esegue i due corpi originali
adattati estratti automaticamente dallo staging (solo tabella attori
simulata): pad logico4 su porta2, quattro porte fisiche, stati missione,
indici invalidi e risultato non modificato. ASan/UBSan-Werror superati.
Il test non sostituisce la futura prova XAM/CMusashi/CPlayerInput guest.

## Gate successivo proposto: gameplay attivo originale dopo New Game

Dipende dalle prove menu/story e dal fix ABI sopra. Rendere selezione
New Game reale, `g_SaveData` chapter1, charId6, missionId0x10001 come nel
fixture story. Cambiare esclusivamente il BIN sintetico e aggiungere i
seguenti dati sintetici, non prendere file del gioco commerciale.

* `PlayerFileLoaders.cpp` mappe originali: char6/Yoyo usa `SSizeCom.bin`
  (shared ID0), `Yoyo.bin/.dat`, common bank10/p_cmn.dat e voice bank19
  `pv_yoyo.dat`. Riutilizzare forme artificiali 18 ossa, collider e
  motion di `generate_boot_player_spawn` e `generate_boot_title_movement`;
  i due gruppi di animazioni non rappresentano personaggi originali.
  Banchi PCM e ADX diagnostico esclusivamente silenziosi.
* `CMission::runNonblockingCmd` CMD44 carica `eFILETYPE_CURRENT_PLAYER`
  id0 leggendo CHARID_P1..P4; in New Game solo P1=6. CMD52 il gruppo Misc
  (verificare la fixture già residente dopo il precedente preload).
  `ResetPlayerGlobals` imposta spawnIndex0 per slot0. `CMD72` argomenti
  `[0,0,0,0,0,0]`, coordinate0 start(1,0,-1), orientamento zero,
  `multipleControllers=0` -> controller4, stato live0, `CPlayerSlots`
  crea state/input e `CPlayer` figlio, che crea `PlayerCamera` viewport0.
  Non invocare manualmente lo spawn, non scrivere g_inputs o globals.
* Camera: originale `PlayerCamera` fa MakeWindow e prepara boost quad /
  entryList, usa Misc; missionFlags1=0 non crea HUD opzionali
  (`SetWindowPartFlags`), non nasconde il gameplay. Conservare il vero
  render path, nessuna forzatura. Ribbons opzionali esclusi dal flag stock
  0x2A già usato nella fixture di spawn; usare 0x62A nel solo BIN
  sintetico, perché `CSunFlareSpawner` crea lens flare su Stage10 se
  il bit negato 0x400 permette la funzione; 0x200 esclude anche Giza opzionale. La funzione lens flare
  resta non collaudata nel gate minimo e deve essere verificata separatamente.
  Non introdurre skip nel codice di produzione. I primi frame esigono camera,
  finestra, pose valide, floor contact, chiavi texture e banchi residenti.
* Input: solo wrapper XAM di prova, con solo pad fisico2 connesso neutro dall'avvio (porta0
  assente). La selezione New Game tramite Start su porta2 deve realmente
  impostare `g_activeController=2`; nessuna assegnazione dal test.
  CMD72 continuerà a produrre controller logico4. Verificare che
  `g_activeControllerInput` coincida con `g_inputs[2]` e non con porta0.
  Dopo alcuni tick di assestamento osservati, impostare un asse sinistro
  parziale per un numero determinato di frame, poi riportarlo a zero.
  `readInput` produce magnitude/angle; `CPlayerInput` state0 converte
  `uint16(magnitude*65535)`, stick angle relativo a `camera->viewYaw`,
  eventuale keepYaw. `CPlayer::UseDefaultStats(FALSE)` deve mantenere
  le statistiche sintetiche del personaggio (non default replay):
  `PlayerMoveStats` flat=1.0, accel=.05, max=2.5 su entrambi i blocchi.
  `ApproachTargetSpeed` su piano: v+=(target-v)*.05/2.5, target=magnitude,
  dopo rilascio si azzera sotto .05. Scegliere durata input sufficiente
  a superare .05 ma a restare nella geometria di prova; prevedere distanza
  coerente con yaw effettivo e testare almeno accelerazione e rilascio.
  L'oracolo indipendente deve usare valori di pad, yaw e curve derivati
  dal codice, campioni autentici e progressione fisica, non simulazione
  sostitutiva. Misurare i delta di posizioni X/Z, y e contatti con piano.
* Script CMD87 mantiene risorse e attori vivi per 60 tick; CMD77 slot0
  elimina il vero input/figli (camera, finestra, collisioni, curve).
  Un secondo WAIT60 garantisce distruzione prima di CMD58 free current
  e CMD66 free misc: verificare rilasci di `current=1/requested=0`,
  shared refCount, banchi, texture e scene actions, quindi
  CMD230/Exit254 e teardown originale fino ad Init. Nessuna forzatura
  di stato, no teardown manuale prima della distruzione proprietario.

## Dopo il movimento: primo obiettivo attivo di missione (solo piano)

Dopo il gate live riuscito e la verifica della camera, estendere una
fixture distinta con un obiettivo realmente generato da un attraversamento,
non soltanto da un timer. `CMission::runNonblockingCmd` CMD92 crea
`PlaneRegion` dalla lista BIN a 0x64 (record `PlaneRegionSource` 0x30,
quattro punti float XYZ). `CMD_LISTENPLAYERPASSEDPLANE` (listener opcode1)
legge `planeRegionsAllocated[args[2]]`, `hitCount` e
`hits[j].controllerIndex == args[0]`, poi scrive il vero flag. Lo slot
è 0 anche se la porta fisica attiva è 2.

Per il percorso +Z su piano artificiale, starting z=-1, scegliere una
sezione z=-0.5 con p0=(-2,-1,z), p1=(2,-1,z), p2=(2,2,z), p3=(-2,2,z).
`CSysPlaneRegionManager::AddPlaneRegion` usa triangoli p0,p3,p2 e p0,p2,p1,
quindi normale -Z; `TestMembers` esige prodotto scalare direzione/normale
negativo, intersezione sul segmento e punto dentro uno dei triangoli.
Spostare il piano in base alla traiettoria già misurata nella prova live,
non modificare fisica o posizione per ottenere un pass.

Dopo alcuni tick di assestamento neutri dell'attore, creare il piano con
lo script stock. Verificare assenza di hit e flag con input neutro; poi
il vero asse XAM della porta2 attraversa. `CPlayer::Exec0Default` pubblica
il segmento precedente/corrente; nel successivo `CActMan::ActionExec`
`TestMembers` precede `recursiveExec0Default`/listener. L'oracolo segue
riga per riga posizione, crossing, `hitCount`, slot0, flag sul tick
successivo, senza impostarlo dal test. CMD93 rilascia regione, CMD77
rimuove attore e figli, WAIT e liberazioni stock, Exit254. Il marker di
uscita richiede proprietari liberati e nessun hit spurio nella fase neutra.
Timeout senza crossing è fallimento, non uscita forzata.

Limitare a una sola regione: il sorgente originale documenta che il
contatore `CSysPlaneRegionManager::used` non viene incrementato, dunque
più regioni possono condividere il buffer di hit. Questa è una futura
indagine con gate multi-regione dedicato, non cambiare il comportamento
alla cieca né presentare questo test a una regione come verifica globale.

## Convalida hardware (successiva, non ancora effettuata)

Il progetto ioQuake360 (https://github.com/Mayo1970/ioQuake360, GPL-2.0)
separa build, smoke Xenia headless e prove RGH effettive da quando il gioco
è avviabile: log accanto all'XEX, screenshot e correzioni con evidenza
(https://github.com/Mayo1970/ioQuake360/blob/main/INSTALLATION.md).
Reuse solo di principi, non importare codice senza verifica licenza.
Il port Dusklight dichiara 720p4x e cali/freeze con opzione 60fps su vera
360 (https://github.com/xenosworks/dusklight-xenon/blob/xenon/README.md).
Quindi verificare prima Xenia con oracoli, poi stesso SHA del candidato
nativo su hardware RGH/JTAG, display reale 640x480/720p, controlli,
reattività, frame-time e memoria con log; nessuna affermazione di FPS
hardware da modalità software Xenia. Restare nei limiti Xbox360, senza
asset originali nel repository o negli artifact pubblici.

## Vincolo di rebase dopo B51 (runtime menu ancora da verificare)

Il correttivo B51 `0f41f4a` normalizza soltanto le tre parole di byte
`PadState.buttonsA/B/C` tramite `LegacyPadWord` nel ramo `PadHost.cpp`
di `native32_core.py`. Il candidato held del pad logico4 modifica lo
stesso ramo: integrare i due cambi prima di un singolo return, mantenendo
sia le conversioni LE dei byte rgbButtons (e trigger B), sia la copia
attiva con guardie bounds. Non applicare un cherry-pick che ripristini
`pad->buttons*` nativi BE o anticipi il return. Assi/POV rimangono nativi.
I test nativi PPC precedenti del menu, test PadHost raw 12 pulsanti e
regressione SnapshotActivePad devono sopravvivere insieme; prima collaudare
il menu e New Game/WAIT/EXIT senza pad logico4 o nuovi shader.

La latenza originaria `PollDevices` copia il DIJOYSTATE precedente nel
tracker prima del prossimo `RefreshDevices`/`CGamepad::Poll`: i pacchetti
scriptati al solo confine XAM sono un tick avanti rispetto a `g_inputs`.
La prova live deve osservare contatori e raw state effettivi e pianificare
il fronte/rilascio, non saltare tick o cambiare l'ordine del polling. Il
provider nativo legacy applica inoltre `to_xpad.deadzone` (stock stickDead20,
from .36) prima dell'inversione Y e scaling CGamepad. Per esempio raw
XAM LY24576 → asse legacy≈26214 → DIJOYSTATE Y=-8000 → magnitude≈.701523
→ WORD≈45974; è stima da verificare sul target, non 40825 ottenuto saltando
il remap. `PlayerCamera::Exec1Default` aggiorna viewYaw dopo phase0: lo
state0 CPlayerInput legge il yaw del precedente tick, da catturare prima
RunFrame. Rispettare camera keptYaw e neutral warmup senza forzare valori.

## Gate live isolato preparato, risultato non ancora su Xenia

Il gate `JET2_BUILD_SYNTHETIC_TITLE_LIVE` è una variante distinta di story.
Il confine XAM espone soltanto la porta fisica 2, anche durante il titolo;
Start fisico viene inviato dopo il roundtrip del menu, pacchetto 9 al
frame71, vero fronte al frame72, rilascio originale al frame73. La scelta
imposta la porta fisica reale 2, non la scrive il test. Il nuovo manager
azzera i KEYRECORD_BASE originali; CMD72 in mission normal-mode e con
`multipleControllers=0` produce invece controller logico4 e player state0,
viewport0, personaggio6. La correzione PadHost B51 dei 12 byte LE rimane
insieme alla selezione della copia attiva, senza ritorni anticipati.

La variante contiene esclusivamente fixture artificiali: Stage10 con soli
punti visuali della regione ampliati a ±64, stessa collisione, modelli
pesati a 18 ossa con materiale esplicito, movimenti/pose inventati, audio
silenzioso. Flags5=0x62A per le tre ribbon, Giza e flare opzionali assenti
in questa fixture. La funzione lens flare/Giza resta non verificata,
nessuno skip di produzione. `CMD44/52/72/87/77/87/58/66` e `CMD230` con
Exit254 sono vere tabelle native. Due WAIT di 60 tick, primo con player
attivo, secondo senza proprietari prima di liberare le risorse. Misc
sintetico già pre-caricato è byte-identico; CMD52 lo registra realmente e
CMD66 lo libera. Il gate verifica i modelli, camera e curve, due banche
silenziose, risorse current/shared, rimozione e ritorno originale a Init.

Dopo assestamento neutro effettivo (contatto e prima draw stock), la
fixture XAM accoda LY24576, pacchetto11: al primo tick il tracker resta
neutro, poi 12 tick effettivi non neutri con asse legacy -8000 e magnitude
≈0.7015, quantizzazione a 16 bit, yaw camera del tick precedente. Il
rilascio pacchetto12 è accodato al campione11 così il campione12 resta
attivo e dal 13 il tracker è neutro. Seguono 16 campioni osservati di
coasting. I test confrontano velocità e traslazione con il vero calcolo
stock e mantengono il contatto su piano. La fixture non forza dati,
velocità, camera, draw list o flag. Le letture `g_inputs[0]` restano
scollegate, `g_activeControllerInput` coincide con porta2 e il player
usa il logico4. `FindPressedController` / `FindUnpluggedController` sono
sottoposti alle query originali con guardie bounds, non a simulazione
che ritorna direttamente un risultato predefinito.

L'oracolo verifica camera e player dentro la regione visibile originale,
materiale e stato skin layer08/PS5; la diagnostica già esistente viene
attivata per al massimo quattro veri RunFrame con camera presente, poi
sempre disattivata. Verificatore indipendente esige il bind programmato
attr003f VS8e83aa3e7e19bdbb PSdddd88f1dee35387 ready1/1 e GPU submit1,
oltre al numero di oggetti e seriale avanzati. I campi completi del submit
provengono dal log nativo del guest, poiché Xenia separa gli argomenti
DbgPrint; il log Xenia e quello nativo devono avere esattamente la stessa
cronologia BEGIN/END, shader e submit-prefix, e il bind/submit pesato
deve appartenere al frame originale DRAW con seriale avanzato. Missing
log, frammenti, duplicati e frame errati sono rifiutati dai selftest. Non è ancora prova di
pixel del personaggio: quella sarà un gate visivo separato, non dedurre
immagini o prestazioni commerciali da questi marker. I tre PPM menu
restano invece verificati da oracolo precedente.

Host locale verificato con i parser nativi reali, ASan/UBSan-Werror:
script/scene, modelli con PackedMaterial, indici skin, 20 animazioni,
collider, stage visuali/contatto, prova porta2 XAM con header xsdk reale,
PadHost LE+snapshot con quattro porte e query CMission. Fixture generator
non sovrascrive directory/artefatti; tutte le 10 precedenti varianti
runtime preprocessate sono byte-identiche; 89 probe precedenti invariati
nella matrice e nuovo probe live distinto. Verificatore numerico e trace
selftest positivi/negativi. Compilazione PowerPC e runtime Xenia pendenti;
non integrare prima della conclusione effettiva del gate story.
