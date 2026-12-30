# Smoke display esclusivamente su Xbox 360 reale

Stesso configuratore del gate compositor (V4X_ROOT, XENOS_DXC,
XENOS_SPIRV_VAL, XENOS_XOST_ROOT, XENOS_GPU_DEVICE_WIN32_INCLUDE).
Due target espliciti EXCLUDE_FROM_ALL, non avviati dai test automatici:

```sh
cmake --build "$GPU_BUILD" --target jet2_xenos_hardware_display_native
cmake --build "$GPU_BUILD" --target jet2_xenos_hardware_display_expanded
```

XEX sintetici, nessun asset di gioco. Avvio su console fisica compatibile
con XEX homebrew, **non Xenia**. Native è il percorso hardware con indici DMA.
Expanded è confronto separato con gli stessi vertici espansi CPU (bug
osservato su Xenia WARP, non attribuito all'hardware). 

360 present consecutivi: prima metà 1280x720 intero schermo, seconda metà
immagine guest 640x480 (4:3), aspect-fit 960x720 con pillarbox nero 160 px sui lati del display fisico 720p. Atteso: alto sinistra
rosso, alto destra verde, basso sinistra blu, basso destra magenta; banda
gialla solo in alto, croce bianca centrale. Se orientamento, colori o bordo
sono errati annotarlo, non cambiare oracle o considerare successo solo dal
log. Gamma/AA non modificati, nessuna misura prestazionale/certificazione.

`XENON HARDWARE DISPLAY PRESENT PASS` conferma che 360 acquire/fence/submit/present sono ritornati senza errore e che i contatori interrupt fisici hanno osservato tutti i flip. **Non conferma i
pixel fisici**; osservazione TV/capture indipendente indispensabile.
Nessuna pretesa di test hardware o Xenia WSI prima che eseguiti.
