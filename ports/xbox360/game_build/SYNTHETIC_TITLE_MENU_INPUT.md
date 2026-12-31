# Gate successivo del menu titolo con ingresso pad al confine XAM

## Preparazione e motivazione

Gate isolato: B50 fallita sul primo ingresso Start; B51 ha confermato i nove step e tutte le tre PPM, ma si è interrotta per fine anticipata del silenzio. Nuova prova runtime pendente. Non
sostituisce il test replay neutro/di movimento né il test visivo del titolo.
I sorgenti sono quelli del progetto originale adattato: CTitleScreen
WaitOneSecond (61 tick), PlayAnimationForward, WaitForPress (state2,
Start verso state3) e PulsePressStart (Start verso state4); RunTitleMenu legge
i fronti/held in g_inputs, salta il cursore1 se saveExists è falso,
e non conferma alcuna scelta se si preme solo su/giù.

Il precedente CPlayDemo da 60 tick termina durante WaitOneSecond,
quindi non può sostenere la prova state2/3/4. Il nuovo generatore
`generate_boot_title_menu_input.py --out <nuova-directory>` prolunga
la demo, il preset neutro non usato (nessun CMD72) e CDemoCamera
statica fino a 180 tick. Aggiunge inoltre tre PackedMaterial sintetici
alle geometrie artificiali degli slot4..6 di Title.dat nelle cinque
varianti linguistiche. In questa variante tutte e sette hanno winding -Z
verso l’osservatore originale (32,-24,-3900), come il gate visuale corretto;
le forme degli slot4..6 sono rettangoli separati, x44..54, Y -14..-10,
-26..-22 e -38..-34, lontani dalle altre quattro forme. Le fixture
precedenti sono invariate. Motivo verificato nel sorgente: CModel::CopyParts
lascia texture=-1 se ModelNode::textures è NULL; DrawMenuItems chiama
SetPartColour che passerebbe -1 a CMGameGL::SetMaterialPart, il quale
indicizza g_materialSlots[index] senza guard. Non è un errore del codice
game, ma una fixture inadatta al menu. I nuovi materiali distinti
sono in layout LE, offset allineato e count1; la creazione originale
alloca tre slot separati (CreateMaterial/StoreMaterial flags0).
Il formato, gli hash e la missione sintetica preesistenti restano
verificati. L’ADX resta silenzio diagnostico inventato, nessuna musica/asset originale.

## Esito B51 e durata indipendente del silenzio

Run 52977571803, job 164031750635, commit 0f41f4a: nove step e
fronti reali ai frame62..70, tre PPM con 27648 pixel controllati
indipendentemente senza errori, palette originale 0→2→0. La prova
completa è fallita con exit80 prima del rilascio, non è un PASS.
Il vecchio ADX finito conteneva 480000 campioni (10 s); il log
misura 130 intervalli di hitch per 10165,9 ms dopo ADX READY e
prima dell'interruzione. Il mixer e i worker CRI avanzano in tempo reale
anche mentre Xenia WARP rallenta i frame. Il controller audio può
leggere state2 prima che l'ADX raggiunga EOF asincrona, coerente
con fail80, mentre fail79 (errore decode) non è scattato. Lo stat
terminale preciso non era registrato.

Da B52 il menu usa 2880000 campioni (60 s) stereo 48000 Hz,
ADX non cifrato senza loop, 3240070 byte CRC32 86668592, SHA256
9975b5cd8d0c333c2e7f7b0b0b00b84eb14f9f99deb6bb10c61c3ad9872810b1.
Genere, header e EOF identici al formato precedente; test host
con decoder reale CRI verifica ogni campione zero e l'EOF. B53 ha confermato il medesimo EOF anticipato da 10 s anche nel gate
visual, dopo entrambe le immagini corrette. Il generatore base usa ora
60 s anche per demo, replay, movement e visual; tutti richiedono il
teardown originale senza EOF prematuro. Menu/story già a 60 s restano
byte-identici. Nessuna modifica di produzione a CRI o mixer.
La prova target richiede state2 e ADX live in tutti i 180 tick
positivi della demo, avanzamento campioni 48 kHz, poi stop
originale e rilascio; in caso di mismatch riporta tick, timer,
stato manager, song, stato decoder, campioni, rate, buffer ed errore.
Marker obbligatorio CONTINUOUS oltre a PPM e release, exit0.
La durata di 60 s è margine del test funzionale, non misura
delle prestazioni reali di Xbox 360.

## Confine di input

Il percorso è reale: CActMan::RunFrame → readInput →
CMusashi::ReadControllers → CGamepad/CDirectInput e provider Xbox
legacy → pads::Read → XamInputGetState. Quest'ultima chiamata e la
corrispondente XamInputSetState sono wrappate esclusivamente al link
del nuovo XEX, come nel gate legacy_input_game_probe già verificato.
Il pad0 risulta connesso neutro fin dal boot, necessario perché
CreateControllerManager salva il connectedMask; nessun altro pad.
Il test non scrive g_inputs, stato titolo, cursore, globals o timer.

La fixture emette un pacchetto Start fisico, rilascio, Start, rilascio, D-pad DOWN,
rilascio, D-pad UP e rilascio. B50 su Xenia (run52975176421, job164023164256) aveva confermato fase0
frame62 state2 ma fase1 frame63 ancora neutra (letture XAM 10144→10148,
exit96), senza raggiungere la palette. Due problemi confermati nel sorgente:
`CMGameInput8::PollDevices` esegue ReadDevices (copia DIJOYSTATE precedente
nel tracker) prima di RefreshDevices/ReacquireDevice/CGamepad::Poll; il
tracker conserva quindi un tick di latenza originale. Si anticipa il primo
pacchetto XAM a frame61 naturale e ogni successivo un tick prima, senza
modificare l'ordine del polling o scrivere nello stato di gioco. Le nove
transizioni reali restano identiche frame62..70. Inoltre `PadState.buttonsA/B/C`
sono viste di 12 byte rgbButtons: su PPC BE vanno ricostruite come parole
LE nella sola lettura PadHost, senza toccare tracker/assi/POV. I trigger
usano la parola B normalizzata. Start fisico (byte8) equivale al bit1
previsto da WaitForPress; A fisico (byte0) equivale al bit4, non al bit1.
Il log RAW verifica pacchetto XAM n+1, trackerStart/hat e down/armed; la
fixture non forza stato, input o palette. Il test host verifica il vero
PadHost con tutti i 12 byte, press/hold/release, due trigger e assi/POV.
L'oracolo attende state2 realmente raggiunto
dall'animazione (non HostTitleSkipPress o HostTitleChoice), esattamente al frame62 (61 tick WaitOneSecond + motion a due frame);
poi ogni pacchetto cambia soltanto lo stato al confine XAM, mantenendo
la latenza originale di un tick. Controlla dopo ogni tick fronti press/held/release, letture
effettive XAM, stato 2→3→4, stateFrames, directionFrames, menuFrames, ultimo movimento e cursor 0→2→0
con saveExists=false. Deve restare state4, cursor0, chosen=false
fino al termine naturale della demo. Controlla prima i tre handle
material e g_materialRefs/inUse, quindi tutti e tre i colori diffuse
realmente scritti da DrawMenuItems (orange 0xFFFFA000 sul cursore,
gray 0xFF646464 sugli altri), senza sostituire le draw. I tre handle
devono tornare liberi alla distruzione originale. Nessuna conferma New Game
(che sceglierebbe chapter1/mission1/player6 e attiverebbe song 0x1E e altre risorse).
Dopo i tre tick di rilascio phase4/6/8, si legge il frame stock già
presentato e si verifica state4, fade reale terminato e seriale nuovo
per lo stesso tick. `DrawMeshWithShader` originale legge colore diffuse
via GetMaterialPart, lo invia a plainShader0 c1; la texture è non legata.
SetProjection/LookAt mappano le tre zone a x448.37..555.35, y90.23..133.02,
218.60..261.40 e 346.98..389.77. Guard band 6 px e tolleranza 8, 9216
pixel per cattura: riga selezionata arancio (255,160,0), altre grigie
(100,100,100), nessuna ipotesi sullo sfondo demo.
Tre PPM reali `jet2_title_menu_first/down/up.ppm`, ciascuna con marker
phase/cursor/frame/seriale legato al tick reale; il verificatore Python
ricava indipendentemente i limiti dalla proiezione e verifica 27648
pixel, oltre ai nove step e sei campioni materiali. Nessuna chiamata Draw
aggiunta o forzatura dello stato. Il risultato non dimostra l'input
fisico o l'aspetto del menu reale.

## Contratto di integrazione del candidato (runtime ancora pendente)

1. Dopo il risultato effettivo movimento e la prova visuale titolo,
   usare un target nuovo con JET2_LOGO_SUSTAINED_COLD_CACHE,
   JET2_LOGO_TITLE_HANDOFF, JET2_SYNTHETIC_TITLE_DEMO_ENTRY e
   JET2_SYNTHETIC_TITLE_MENU_INPUT; senza REPLAY e senza MOVEMENT.
2. Aggiungere `title_menu_pad_fixture.cpp` al target, link flags
   `-Wl,--wrap=XamInputGetState -Wl,--wrap=XamInputSetState`, limitati al
   target prova. La normalizzazione byte PadHost è la correzione PPC
   condivisa separata; niente modifiche desktop. Mantenere V4X offscreen.
3. Guardare l'include title_menu_input_oracle.hpp e fixture_ready()
   in title_demo_entry_oracle.hpp; durata 180 solo sotto macro nuova
   (tutti e tre controlli entry.frames, timer iniziale e lastTimer);
   istanziare Observation prima del loop, chiamare inspect(screen)
   dopo il normale RunFrame, e complete() prima del rilascio finale.
   Non saltare alcun gate precedente di setup, ADX e teardown.
4. Generare fixture separata, verificare parser host e test pad
   (actual xsdk kernel.h, test sul solo confine scriptato). Copiare
   verify_title_menu_input.py nel bundle e richiedere il suo oracolo
   indipendente; conservare anche 8 PPM, durata logo e cache 18/10.
   Richiedere inoltre i sei campioni MATERIAL, tre PPM e il marker RELEASE dei tre slot. Il marker STATE non basta: richiedere exit guest0 e lifecycle,
   poi eventuale PASS del nuovo gate. Timeout come gate titolo lungo,
   adeguato ai 120 frame aggiuntivi.
5. Validare eventuale nuova variante shader nel percorso
   DrawMenuScreen/DrawMenuItems; non disabilitare le vere draw
   per fare passare il test. Il gate visuale separato può fornire
   le correzioni shader di state1/2, ma non prova da solo il menu.

Host: parser prova soltanto formato demo/camera/preset e negativi;
Il parser verifica anche i 15 materiali effettivi nei cinque file titolo, inclusi troncamenti, winding dei 7 modelli e frustum del titolo. Il test pad prova porta0, Start/D-pad, cambio pacchetto, assenza altre porte
e parametri invalidi; selftest oracolo respinge ordine/fronti/cursor
errati, letture non progredenti, palette PPM errate/nere e seriali duplicati. Verifiche target/interfaccia da fare.

Nota per il futuro gate movimento live: `host/xbox360/input.cpp::to_xpad`
applica la deadzone/rimappatura legacy (`stickDead=20`, soglia iniziale .36)
prima di CGamepad. Per un asse LY XAM 24576 si stima LY legacy 26214,
DIJOYSTATE Y=-8000, magnitude PadHost circa .701523 e WORD circa45974,
non il valore ricavato saltando l'adapter. Misurare i valori sul target e
rispettare la latenza del tracker, senza cambiare la deadzone di produzione.
