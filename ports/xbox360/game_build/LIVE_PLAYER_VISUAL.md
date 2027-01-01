# Prima immagine del player originale su Xbox 360

Gate separato `titlelivevisual`, non modifica il gate B55 `titlelive`.
La fixture usa cinque MDLB artificiali negli slot 0,1,2,5,9 richiesti dal
Blink stock. Cambia soltanto tre coordinate per mesh (triangolo
(-1.5,.2,0),(1.5,.2,0),(0,2.4,0)), entro il raggio originale 3, e
il mark sintetico chapter1 key0x102 a BC2 magenta. Nessun asset del gioco.
Il file Yoyo.dat è 13972 byte, SHA256
8c3636fc1a36504033608a3ec6a0ed6ec411769a11957160d69b91eed67ecca8.
Mark 1MiB SHA256 82ace6f78574314718c1854b36e70f81099a2fb58e32e9d257bb1ff8baf497df.
Fixture B55 96 file vs variante98: cambiano solo i due payload e due
manifest di ascendenza; marker e manifest aggiuntivi, tutto il resto identico.

B55 effettivo run52989290061: camera eye(1,18,-39), regione0 visibile,
RunFrame2579→2580 serial2580, quattro draw pesati VS8e83aa3e7e19bdbb,
PSdddd88f1dee35387, texture0/2 e quattro outline VSf7b07a16d7755556.
Il nuovo gate conserva l'intero percorso originale New Game, Blink,
input fisico2/logico4, moto, teardown. Cattura solo il frame stock già
presentato, verifica la proiezione delle due matrici ossee e i pixel;
nessuna chiamata draw/clear/visibilità aggiuntiva. Host verifica
indipendentemente i 4 tracciati del vero interprete VS stock, lo stesso
serial e i pixel PPM interni (margine 2 pixel fissato prima del target).
Rifiuta nero, marker fuori sagoma, alterazione seconda matrice, trace
mancante o proiezione divergente. Restano obbligatori tutti gli oracoli
B55. Prove host parser reale cinque MDLB, C++ UBSan, Python mask/trace
selftest e sintassi TU staged superate. Preprocess modalità live originale
identico byte per byte. Il collaudo dei pixel reali Xenia è ancora da fare.


## B56, prova effettiva e correzione della temporizzazione

Run 53126804305, commit 15d205b6; job visual 164516657599.
XEX 7938048 byte SHA256
98faa1199b56bde5375d71f5e2684b4fee5b4f0d93db3e5b0ac407351b30c0a5.
Il gate si arresta correttamente a exit110: PPM640x480 SHA256
41e99ea5a67726ac5ea2bb37c4be233c28cc433ce8593be5a7093350f5d34707,
306831 pixel neri e 369 di colore (26,0,26), tutti i 202 interni
della sagoma calcolata non sono ancora magenta pieno. Quattro VS stock
e submit GPU realmente effettuati; proiezione indipendente
(335.814,384.043)(304.190,383.999)(320.000,361.664) concorde.
Archivio diagnostico 18396069920 SHA256
22a6383fafeddb9e7ea3034f5016a7f4f8bb71ed3443acd63d8f0bddf3e93ba6.

CMission::Setup3 imposta SetFadeEndColour(0,1/60);
CFadeManager::Exec0Default decrementa alfa nero e DrawListDefault
disegna l'ultimo quad schermo. Il colore attenuato 26/255 è compatibile
con sei passi naturali. B56 conserva anche la prova del quad finale
dopo le quattro coppie body/outline.

Correzione separata: nel gate visual si osserva ancora il primo
RunFrame stock per il draw, senza cambiare input o tempi missione.
Si aggiunge un secondo, distinto, RunFrame quando prima e dopo sono
già a zero tutti i canali di CFadeManager e dell'overlay PlayerCamera,
con m_bFadeOver e fadeDone veri. Il guest richiede questo frame prima
del CMD77 originale, senza estendere WAIT o impostare fade/visibilità.
Il host verifica entrambe le tracce (separate cronologicamente) con
lo stesso oracolo GPU B55 e richiede marker FIRST_FADE/CLEAR_FADE
coerenti tra log Xenia/nativo; il mask RGB pieno preesistente non cambia.
Prove host C++ TU staged, preprocess modalità vecchia identico e
selftest positivo/negativo di entrambe le tracce superati.
Il gate dopo la correzione deve ancora essere collaudato su Xenia.
