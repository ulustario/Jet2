# Pavimento live sintetico: prova host tenuta separata

Checkpoint di ricerca, non ancora target XEX né workflow. Mantiene il
gate visual esistente e tutti i suoi file originali. La variante genera
due sole mesh artificiali Stg10_00/01.dat da 392 byte, ciascuna una metà
del pavimento di collisione già presente x,z[-8,8],y=0. I triangoli sono
(0,1,2),(0,2,3) con normale +Y, coordinate baked e traslazione nodo zero,
sphere centro x=-4/+4 raggio9. StageBin::DrawStatic fase0 tipo0 usa la
mesh baked; kind1/mode2 seleziona drawMode6, lighting off, texture stage0.
CStageRegions::GetLightSettings copia fogEnable=0 della regione fixture,
LightStack::ApplyPartLights lo applica. Non forziamo culling/fog/depth:
winding positivo nello schermo stock verificato geometricamente.
Texture BC1 4x4 color selectors zero, chiavi D2000001/2, ciano e giallo.
Nessuna nuova geometria commerciale, shader, fisica, input o musica.

Da variante visual98 file a floor100: cambiano solo i due DAT e
synthetic_title_full_preload_manifest.json, aggiunti marker+manifest.
SHA DAT00 8f2e102a3f870dfaa8c945e23abcf55dcea80bf16336c8e9ea6bc608b939e5b5
e DAT01 7917b0f3fe6e8f867c8eda47c9c7caa1d48e66aa54ba3a3c7147283c112b44a0.
Collisione Stage.bin, actor, mark e audio silenzioso identici byte per byte.

PlayerCamera::DrawListDefault fase0x13 SetProjection stock FOV, near1,
far5000, LookAt eye,target,roll; PlaceBehindPlayer roll0 FOV0x3555,
eye=(1,18,-39), target=(1,14,-1) in B56. Proiezione completa del
pavimento (205.25,426.86),(242.80,351.34),(380.04,351.34),(409.25,426.86).
L'oracolo C++ calcola indipendentemente z prospettico; l'host Python
usa l'intersezione del raggio world-space col piano y=0 per verificare
il vero pavimento dietro l'attore. Entrambi con margine geometrico
2 pixel fissato prima del target, rifiutano colore fuori sagoma, piano
sopra attore, modello di profondità errato e immagine nera. Il C++
può proiettare parzialmente fuori viewport (clip al dominio 640x480).
Il body magenta deve prevalere sulle zone di sovrapposizione reali.
Autotest con dati CPU shader effettivi B56, solo figura sintetica:
5786/5391 pixel floor interni non coperti, 202 body interni,
191 sovrapposti, separazione minima depth camera-space 1.174199.
Non sono pixel mosaico Xenia B57: solo prova host indipendente.

Eseguire generator con --out directory nuova, test_live_floor_fixture.cpp
con include src (parser originale bounded stage/model/BC1) e i due DAT,
test_live_floor_mask.cpp C++17 UBSan, verify_live_floor.py --selftest.
ASan/UBSan parser e C++ UBSan, Python indipendente superati. LSan locale
non utilizzabile sotto ptrace (test ripetuto con detect_leaks=0).
Il wiring al vero RunFrame e la prova runtime attendono il gate B57.

## Wiring separato dopo B57

B57 reale run53128790423 job164522648161 PASS: primo draw frame2579
global fade E5000000, camera zero; frame2635→2636 actor58, entrambe le
dissolvenze naturalmente a zero. PPM SHA26f0ab548c85884e861098e5f112dd8efbfa8fdd8b4dc536e14b62a97d77efc2,
344 magenta, 206 interni 0 errori. Camera effettiva finale eye
(1,18,-34.101). Nessuna estensione WAIT.

Nuovo target titlelivefloor è separato da titlelivevisual. Riusa la
cattura naturale B57 e aggiunge soltanto l'osservazione della registrazione
di due StageModel kind1/mode2, texture slot distinti, mesh due triangoli.
Verifica effettivi eye/target/roll/FOV, trasformazione due ossa, frame e
serial; il PPM resta quello del vero RunFrame. L'host verifica entrambe
le tracce B57, quindi due reali draw stage fixed-function BC1 4x4
(cull2, depth test/write6, due triangoli, prima del body, submit GPU
con risorse inizializzate), pixel e profondità via raggio world-space
indipendente, in corrispondenza dei medesimi tre vertici VS effettivi.
Nessuna chiamata draw aggiuntiva né impostazione di stato di rendering.
Tutte le 92 definizioni probe B57 intatte; nuovo caso distinto, host
syntax TU e preprocess modalità B57 visual byte-identico. La nuova
campagna serve a verificare il vero render Xenia, non è ancora verde.
