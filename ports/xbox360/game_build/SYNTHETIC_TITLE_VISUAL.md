# Gate: due pose del disegno animato originale del titolo

Questo gate è separato dai gate precedenti demo (60 tick senza player) e replay
(60 tick con CMD72): nessuno di questi dimostra che `CTitleScreen` sia visibile.
Il presente candidato integra una variante XEX separata e un job CI, con guardia visual-only; non cambia la logica di gioco o il codice di produzione.
Non è una riproduzione grafica del titolo commerciale: tutti i dati sono forme
geometriche originali sintetiche, l'ADX preesistente è silenzio diagnostico.

## Confine verificato nel sorgente

Dal sorgente decomp pinned `c4180434` (materializzato da `prepare_game.py`):
`JSRF/Files/CPlayDemo.cpp::Exec0Default` crea `CTitleScreenHost` con flag
0x10003 (CAMERA | NODRAWLIST | DRAWLAST). Il costruttore in
`JSRF/Menu/CTitleScreenHost.cpp` crea il vero `CTitleScreen` figlio.
`JSRF/Event/ActMan.cpp::drawCameras` fase 4 azzera depth/stencil, visita
camera ordinata con matrice identità, drawChildren e drawLateTree. Il figlio
visita il draw table originale per stato. `CTitleScreen::WaitOneSecond`
richiede 61 Exec0 prima dello stato1; `CPlayDemo` inizia la dissolvenza finale
quando timer <=60, quindi con la vecchia fixture 60 non si può osservare
l'animazione iniziale a fade completamente aperto.

`CTitleScreen::DrawAnimationFrame` disegna direttamente il modello 3 con
`motions[0]` e frame corrente. `WideParseTitleDat/Bin` conserva 7 slot e
associa il reale banco chiavi ai modelli in `FileManager::readTitle`. Il
modello nuovo usa lo stesso schema MDLB/mesh0x112 (XYZ/normal/UV) della prova
stage, due triangoli (orari nel framebuffer Y-down), una texture BC1 4x4 color magenta pieno e una motion
translation-only. `CModel::DrawPlain` con flag0x40, lighting off, usa
`g_lpMusashi->plainShaders[0]` e `DrawAnimated`/kind5
(`ModelMeshDraw.cpp::DrawMeshWithShader`) che setta matrice, texture vera,
diffuse bianco e invia il buffer originale. Programma VS originale
`g_plainProgram0` attr0007 già esportato nel batch44 (key
cacd664237aa095f/CRC6e7d1362/5133, entry vs151). Lo shader PS è generato
dalle combinazioni di texture/stato effettivo: se manca una key, catturare
il log, derivarla dal sorgente originale e verificarla; non sostituire
shader/pipeline alla cieca.

`CTitleScreen::SetView` usa eye(32,-24,-3900), target(32,-24,0),
FOV0xB6, near1/far4000, bias -5. `CMGameGL::SetProjection` e
`MUSASHI/MMath.cpp::Tan` quantizzano il mezzo angolo via (91 >> 4) = 5,
tabella4096. Per 640x480 4:3 e pixelAspect1 la scala analitica è
320/tan(5*2π/4096)/3900 = circa10.697614 px/unità. Geometria slot3
x14..26, y-30..-18 e motion translation x0..24:
posa0 ROI (127,176)-(256,304), posa23 ROI (384,176)-(513,304).
Controllare internamente colore (255,0,255) tolleranza8 e fuori ROI
la sua assenza, ignorando solo una fascia di sei pixel sugli spigoli.
Non imporre nero al resto della scena vera. Per ciascuna posa
301032 pixel controllati, 13572 interni. Richiesti PPM reali,
contatore capture fresco dall'effettivo swapDefault e matrice originale
x -32→-8, y+24, z3900. Nessuna chiamata Draw nel test.

La nuova fixture dura180 tick. Motion24 pose: primi6 fermi, poi 12
passi di +2 unità, ultimi6 fermi. Stato1 da frameCount61, stato2
da84, la dissolvenza terminale inizia a timer60; nessun input scriptato,
nessun salto di stati, non c'è CMD72. Gli altri asset artificiali,
mission/stage, audio, cache e logo sono invariati a parte questo bundle.

## Integrazione applicata al commit 6fa2d1f (candidato non ancora avviato)

Creare una **nuova** variante XEX (es. `jet2_360_synthetic_title_visual`)
con macro stock `JET2_LOGO_SUSTAINED_COLD_CACHE JET2_LOGO_TITLE_HANDOFF
JET2_SYNTHETIC_TITLE_DEMO_ENTRY` più solo `JET2_SYNTHETIC_TITLE_VISUAL`.
Non mescolare la macro REPLAY/MOVEMENT in questa fixture. Riutilizzare
esattamente le librerie, capture opt-in e oracle logo/cache del demo.
Nel codice già esistente `title_demo_entry_oracle.hpp`, aggiungere
soltanto sotto nuova macro:

- include `title_visual_oracle.hpp`; nella funzione fixture_ready chiamare
  `jet2_title_visual::fixture_ready()`.
- una macro locale `JET2_TITLE_DEMO_TEST_DURATION` = `jet2_title_visual::duration`
  quando la macro visiva è attiva, token 60 altrimenti; usarla solo per i tre
  confronti/assegnamenti originali `file->entries[0].frames`, `demo->timer`,
  `lastTimer` (controllare anche camera entry durata180 quando visivo).
- dopo convalida titolo residente chiamare `jet2_title_visual::valid_loaded(title)`,
  costruire `jet2_title_visual::Observer visual`. Conservare ogni verifica
  già presente (stage, audio, owner, cache, non-spawn).
- prima di ogni RunFrame sotto la macro salvare `beforeFrame=HostFrameNumber()`
  e `beforeSerial=Jet2StageCaptureSerial()`; dopo il RunFrame e recupero
  degli attori chiamare `visual.inspect(screen,beforeFrame,beforeSerial)`
  e fallire con l'errore esatto restituito. Non forzare alcuno stato o draw.
- prima del teardown/check finale richiedere `visual.complete()` e
  `visual.freed()` (chiave titolo liberata dopo gli owner).
  Emissione PASS visivo soltanto dopo tutte le verifiche di lifecycle.

Nuova directory bundle e fixture con `generate_boot_title_visual.py`.
Nuovo job CI usa lo stesso harness Xenia e i marker precedenti del demo,
aggiunge stati1/2, due marker PIXELS e PASS visivo. Conservare tutti i controlli
della vecchia suite (non sostituire il replay o il demo): oracoli 8 PPM
logo/chronology, cache18 copie/10 CMP, rilascio risorse e guest exit 0.
Invocare anche `verify_title_visual.py --log LOG --dir ARTIFACT` dopo
run effettiva; riga di comando/marker e digest XEX nei log, artefatti
PPM+log separati. Prevedere timeout limitato per circa 120 tick addizionali,
nessun servizio/runner a pagamento. Nessuna dichiarazione su prestazioni reali.

## Riproduzione delle prove host isolate

Da `ports/xbox360/game_build`:

```sh
python3 -B generate_boot_title_visual.py --out /tmp/jet2-title-visual-empty
g++ -std=c++17 -Wall -Wextra -Werror -fsanitize=address,undefined \
    -I<staged-source>/src test_title_visual_fixture.cpp -o /tmp/title-visual-fixture
ASAN_OPTIONS=detect_leaks=0 /tmp/title-visual-fixture /tmp/jet2-title-visual-empty/fixture
python3 -B verify_title_visual.py --selftest
```

La disattivazione LeakSanitizer è necessaria nel sandbox ptrace; ASan e
UBSan sono attivi. Test host effettivi: parser originali 5 coppie lingua,
BC1/mesh/banco chiavi/motion 24 e demo180, rifiuto dati troncati, 88 entry
manifest con hash/size, oracolo PPM accetta immagini sintetiche delle due
pose e rifiuta pose scambiate/PPM tronchi/pixel interni errati.
L'intera TU guest nuova è sintatticamente verificata con i veri header staged e compat di build; sette varianti precedenti (default, midfade, coldcache, handoff, demo, replay, movement) hanno output preprocessor identico byte per byte. Workflow actionlint e YAML PASS, 86 entry precedenti identiche per dizionario, una aggiunta; stage floor e full preload host PASS. Nessuna compilazione PPC né esecuzione Xenia di questa variante ancora.

## Diagnosi runtime batch 47/48 e verso degli indici

- Run 52968496534, job 164000989036: stato1 frame61, matrice corretta,
  PPM interamente nero (307200 pixel), errore interno13572; ZIP artefatto
  18331901622 sha256 `5f41f5d18117ba5ee5954b679b418725ef5d185d8638a89fc4510c64c839a4d7`.
- Run 52971022325, job 164010398867: stesse coordinate CPU reali
  (127.443,175.814)→(255.814,304.186), z .832843, w29.913214, VS151
  cacd664237aa095f/PS234 d0806c7a3049741a pronti; GPU submit1, texture
  BC1 4x4 inizializzata, scissor intero, CULL_BACK=2. ZIP 18331739189
  sha256 `8473461859a2e442ddfe963190ca2c0a23d143e04a586b1017e5452f162e02e5`.
  Frame reale resta nero. La causa più diretta è il verso antiorario del
  quadrilatero sintetico, ereditato dal test stage che disabilitava il cull.
  Il titolo conserva 0x901 (backface cull), tradotto in
  VK_CULL_MODE_BACK_BIT/VK_FRONT_FACE_CLOCKWISE; viewport Y-down tramite
  DXC invert-y. La correzione inverte solo gli indici dei triangoli
  (0,2,1 / 0,3,2) in tutte le cinque fixture lingua; nessun cambio al
  renderer, materiali, geometria, oracle, area, colori, motion o test precedenti.
  Il parser host controlla entrambi i triangoli e pose con area orientata
  positiva nel framebuffer Y-down. La prova finale Xenia resta da eseguire.
