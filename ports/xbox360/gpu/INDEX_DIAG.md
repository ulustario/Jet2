# Isolamento index buffer Xenos

Run 52764290794 conferma: index16 e index32, depth off o ALWAYS,
nero; non-indexed (stesso shader, depth attachment, raster) 496
pixel verdi. Il problema è nel percorso index DMA/fetch, non depth.

SDK pinned `xsdk/src/gpu_draw.c::xsdk_gpu_draw_indexed` scrive
PM4_DRAW_INDX, VGT_DRAW_INITIATOR, indirizzo GPU, VGT_DMA_SIZE
`(index_count | DMA_SWAP_8IN16) << indices_32_bit`; allinea
2 byte per uint16 e 4 per uint32. `xsdk/docs/HARDWARE.md` milestone
12 verifica su console reale sia 16 che 32 bit e precisa memoria
big-endian CPU, swap 8-in-16/8-in-32. `Vulkan4Xenon/src/queue.c`
somma firstIndex*2/4 e sposta il vertex stream per baseVertex;
invalidate globale al submit, memoria host coherent. Per questo
non dobbiamo cambiare tutti gli indici a LE solo per tentativi.

Nuovo target `jet2_xenos_index_diag.xex`: conserva i sette frame
precedenti e aggiunge sei frame, quad verde atteso 1024 pixel.
Tutti i nuovi casi depth off, baseVertex=0, firstIndex=0, stesso
shader/pipeline, buffer dati verificato con remap+memcmp prima del
draw. Quattro buffer diretti senza i junk indices: native16, native32,
LE16 e LE32 espliciti (diagnosi soltanto); due ulteriori casi binding
offset 6/12 sugli stessi buffer precedenti invece di firstIndex=3.

Mosaico `jet2_index_diag.ppm` 832x64, singole immagini come prima e
`jet2_geom_{native16_first0,native32_first0,LE16_first0,LE32_first0,native16_bind6_first0,native32_bind12_first0}.ppm`.
Marker `XENON_INDEX DIAG <caso>: green=... colored=...`.
Il target diagnostico non rende verde la scena originale fallita:
exit=1 quando l'oracle originale non passa.

Se nativo first0 passa e offset no: problema indirizzo/start DMA.
Se LE passa ma nativo no: differenza swap emulatore/SDK da confermare
(confronto su hardware reale e/o GPU Vulkan Xenia). Se nessun indexed
passa, confrontare trace PM4/indici Xenia e SDK; emulatore WARP o
pipeline cache possono essere il blocco, non correggere cieco.
