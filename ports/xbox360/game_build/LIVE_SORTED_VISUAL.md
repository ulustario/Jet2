# Stage sorted translucent: checkpoint host separato

Nessuna integrazione nel renderer o CI ancora. Dopo la variante floor,
si appendono due oggetti artificiali tipo1 alla lista StageVisuals della
regione0. I due oggetti floor precedenti sono copiati byte per byte nella
nuova lista, le coordinate di collisione e rail e gli offset delle
regioni precedenti non cambiano. Modello count4, stessi due set:
ogni set mantiene la mesh/texture floor e aggiunge una mesh locale e
texture BC2. Da floor100 file a sorted102: cambiano Stage/Stg10_.bin,
Stage/Stg10_00/01.dat e i tre manifest antenati necessari, aggiunti
marker e manifest. Tutte le altre risorse sintetiche, input, missione,
camera, audio silenzioso e collisione restano identiche.

- Stage.bin 9600B SHA da407fcd832032021f428ae3acebaf891199c35ecaf27496c23a5c60cfd1ea4d
- Stage_00.dat 784B SHA b417a28bafdd4fc9bc7f8d00bd46a3a3884731ac4f3f5e016db97ffd28111b75
- Stage_01.dat 784B SHA f4ede894fe26f1931e859ebaee0582b371aaf017b1d53a3be6c2bc3081085fb9

CStage::DrawListDefault fase7→StageBin::ListSorted, fase8→DrawSorted.
CActMan pass0x100 abilita alpha blend. ListSorted trasforma il centro
della mesh tramite StageObject.matrix, usa depth+r, ramo positivo
float bits|0x80000000, quattro RadixPass decrescenti. DrawSorted riapplica
la matrice reale e stage1VOffset per ogni oggetto. StageBin ctor alloca
StageDraw dal totale oggetti regioni. Quindi la fixture scrive volutamente
near prima di far (modello2 blu z−2, modello3 rosso z+4), stessa sfera
raggio4 e local rect x±3 y±2.5 a z0, traslazioni world x6 y12,
float offset .125/.375. Indici (0,1,2),(0,2,3) e normale −Z, winding
positivo nello schermo stock. Sorgente BC2 flag0x206, alpha nibble8
ripetuto (136/255), due chiavi D2000003/4, opaco solo parzialmente;
blending standard SrcAlpha/InvSrcAlpha su nero produce (63,0,136) dopo
far rosso poi near blu. L'ordine inverso dà (136,0,63), distinguibile.
Nessuna modifica allo stato di blend/depth/ordinamento.

Oracolo C++ calcola proiezione e sort keys per camera e verifica i pixel
interni con margine geometrico2, depth prospettico e tre colori
(near-only, far-only, overlap), rifiuta colore fuori sagoma. Python
indipendente usa intersezioni raggio world coi piani z−2 e +4 per
verificare profondità. Con eye B57 (1,18,-34.101) e target di esempio
coerente (1,14,3.899), FOV0x3555, pannelli proiettati x341..423,
y234..305, separati dal floor/body sotto y360. Non è un'esecuzione Xenia:
test host sintetico dà near1504, far244, overlap2375, gap6.040009,
chiavi c21235ff/c22a143d; ordine invertito, marker fuori sagoma,
profondità invertita e nero rifiutati. Parser bounded nativi Stage.bin,
stage modelset, MDLB/BC2 ASan+UBSan PASS (LSan locale sotto ptrace
disattivato), mask UBSan PASS, Python PASS. Prima del runtime verificare
il B58 floor reale, poi aggiungere un target separato con osservazioni
read-only dei draw list sort, dei due quad GPU e dei pixel effettivi:
nessun draw finto, nessuna forzatura del renderer.

## Wiring separato dopo B58 effettivo

B58 floor Xenia run53130852144 job164529588380 PASS; frame2636→2637,
eye=(1,18,-34.101394653), target=(1,14,3.898605824), roll0,
Tan stock0.765703499, body206 e floor8887/8632, sovrapposti158,
depth gap1.088540, zero errori. La taratura host sorted aggiornata
usa questi valori camera effettivi: near1497, far244, overlap2383,
gap6.039995, chiavi c2123665/c22a14a3. Ancora test host sintetico.

Nuovo target titlelivesorted, macro JET2_SYNTHETIC_TITLE_LIVE_SORTED,
mantiene tutte le prove natural fade, camera/player/floor/input e
lifecycle B58. Sola osservazione stage->drawList dopo RunFrame:
due veri StageDraw, far id3 prima di near id2, actual depth e chiave
radix positiva originale, matrice e offset .375/.125 realmente usati e
texture slot distinti. Verifica PPM stessa camera/fade/serial con
blend esatto ±2 predefinito. Host ricontrolla l'intera traccia nativa
e Xenia, identifica due veri submit BC2 con stato SrcAlpha/InvSrcAlpha
prima di isolare solo questi blocchi per il checker floor-specific B58,
senza riscrivere log né saltare i nuovi draw. Intera immagine e floor
ray checker B58 rimangono obbligatori. Host fixture parser confronta
i due DAT e Stage.bin realmente generati nella precedente bundle floor
sullo stesso runner; niente generazione duplicata. Preprocess B58 floor
con macro sorted off identico byte per byte; new TU staged host syntax,
parser ASan/UBSan, mask UBSan, due oracoli/selftest negativi PASS.
Nuovo caso separato da tutti i 94 probe B58, che restano identici.
Il nuovo XEX e la prova visual Xenia devono ancora essere collaudati.
