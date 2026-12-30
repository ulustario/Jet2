# TalkEventFiles: variante nativa Xbox 360

Il parser originale usa esattamente il layout delle tabelle di dialogo già
normalizzate da Xbox360EventScene.hpp. L'adattatore invoca quel modulo:
TE è trattato come tabella a cinque lingue; PTE (se presente sul disco) come
tabella a sei, ricostruendo cinque slot e conservando i byte dei testi.
Il parametro esplicito impedisce di interpretare un PTE troncato come TE.
Il selettore originale g_Language 0..4 resta invariato; la routine pura
supporta anche la scelta italiana 5, ma non introduce un nuovo menu.
Se manca il testo richiesto e esiste quello inglese, usa lo slot 1.

TalkCam usa i quattro descrittori originali: header esterno, animazione
dopo due entry e offset relativi dell'input. I campi/offset sono letti LE
con controllo della dimensione. WideLoadCameraSized costruisce l'animazione
nativa già usata dagli altri loader; CameraBlock di 64 byte viene convertito
senza inversione Z arbitraria (il loader originale non la esegue sui blocchi
input). Entrambe le copie restano associate al file tramite WideOwn.
Su dati non validi il port libera il file e segnala errore fatale, non
dichiara il dialogo pronto.

Verificato: fixture sintetica host ASan/UBSan 5/6 lingue, slot italiano,
fallback inglese, taglio dell'ultima pagina, record camera troncati e offset
non validi; staging stretto e compilazione effettiva del TU TalkEventFiles
con ABI host di audit. La prova PPC del helper e il collaudo con TalkCam/TE/PTE
di una copia di gioco autorizzata restano necessari. Nessun asset incluso.
