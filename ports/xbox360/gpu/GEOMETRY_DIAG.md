# Diagnostica indipendente sulla geometria tutta nera

Run 52763032693 ha prodotto frame originale interamente nero (4096
pixel) e ciano controllo corretto, 912 errori. Nessun errore di init,
shader o submit. Il target originale `jet2_xenos_geometry` conserva
oracle e struttura. Il nuovo target `jet2_xenos_geometry_diag` non
trasforma un errore in PASS: produce e ispeziona tutti i frame, poi
ritorna lo stesso verdetto originale.

Sette frame nel mosaico `jet2_geometry_diag.ppm` 448x64, disponibili
anche separatamente in `jet2_geom_*.ppm`:
1. original: stessa scena depth LESS e clear=1 (verdetto immutato)
2. clear: controllo ciano
3. index_no_depth: quad verde via uint16 firstIndex=3, depth OFF
4. index_always: stesso quad, depth ALWAYS con write
5. draw_no_depth: mezzo quad verde con draw non indicizzato e depth OFF
6. clear_075: stessa scena originale con depth clear 0.75; tutti gli
   Z sono <=0.6 quindi l'oracle della scena resta identico
7. index32_no_depth: quad verde via uint32 firstIndex=3 e depth OFF

Marker `XENON_GEOMETRY DIAG <caso>: green=... colored=...` e
`XENON_GEOMETRY DIAG clear 0.75: checked=... errors=...`.
Il target diagnostico non cambia condizioni di accettazione: se la
scena originale fallisce, exit=1 dopo salvataggio dei dati.

Comandi: stessa configurazione CMake di GEOMETRY.md,
`cmake --build /tmp/jet2-xenos --target jet2_xenos_geometry_diag`.

Interpretazione: se i quad depth-off funzionano e LESS no, isolare
depth clear / HiZ / depth comparison. Se nonindexed funziona ma
entrambi gli indexed no, isolare index fetch. Se uint32 funziona e
uint16 no, isolare endian e indirizzi index16. Se anche nonindexed
non funziona, controllare stato raster/depth attachment / pipeline
rispetto al triangolo RGB già passato. Non abbassare l'oracle.
