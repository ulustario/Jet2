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
