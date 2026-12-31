# Gate successivo del menu titolo con ingresso pad al confine XAM

## Preparazione e motivazione

Gate isolato, integrato in un candidato trattenuto per una futura prova PowerPC/Xenia. Non
sostituisce il test replay neutro/di movimento né il test visivo del titolo.
I sorgenti sono quelli del progetto originale adattato: CTitleScreen
WaitOneSecond (61 tick), PlayAnimationForward, WaitForPress (state2,
A verso state3) e PulsePressStart (A verso state4); RunTitleMenu legge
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
verificati. L'ADX rimane il silenzio inventato
del precedente gate, nessuna musica/asset originale.

## Confine di input

Il percorso è reale: CActMan::RunFrame → readInput →
CMusashi::ReadControllers → CGamepad/CDirectInput e provider Xbox
legacy → pads::Read → XamInputGetState. Quest'ultima chiamata e la
corrispondente XamInputSetState sono wrappate esclusivamente al link
del nuovo XEX, come nel gate legacy_input_game_probe già verificato.
Il pad0 risulta connesso neutro fin dal boot, necessario perché
CreateControllerManager salva il connectedMask; nessun altro pad.
Il test non scrive g_inputs, stato titolo, cursore, globals o timer.

La fixture emette un pacchetto A, rilascio, A, rilascio, D-pad DOWN,
rilascio, D-pad UP e rilascio. L'oracolo attende state2 realmente raggiunto
dall'animazione (non HostTitleSkipPress o HostTitleChoice), esattamente al frame62 (61 tick WaitOneSecond + motion a due frame);
poi ogni pacchetto cambia soltanto lo stato al confine XAM prima del prossimo
RunFrame. Controlla dopo ogni tick fronti press/held/release, letture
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
   `-Wl,--wrap=XamInputGetState -Wl,--wrap=XamInputSetState`, senza
   modificare gli archivi originali condivisi. Mantenere V4X offscreen.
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
Il parser verifica anche i 15 materiali effettivi nei cinque file titolo, inclusi troncamenti, winding dei 7 modelli e frustum del titolo. Il test pad prova porta0, A/D-pad, cambio pacchetto, assenza altre porte
e parametri invalidi; selftest oracolo respinge ordine/fronti/cursor
errati, letture non progredenti, palette PPM errate/nere e seriali duplicati. Verifiche target/interfaccia da fare.
